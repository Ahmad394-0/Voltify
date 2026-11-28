// Voltify: Arduino (serial) -> C++ bridge -> MASM processing -> web dashboard
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

#include "dashboard.h"

#pragma comment(lib, "ws2_32.lib")

#pragma pack(push, 1)
struct Sample {
    unsigned short mv;
    unsigned short mv_adc;
    short ma;
    short t10;
    unsigned char present;
    unsigned char flags;
};
struct Result {
    unsigned short avg_mv;
    short avg_ma;
    unsigned short minutes;
    unsigned char soc;
    unsigned char state;
    unsigned char cutoff;
};
#pragma pack(pop)

static_assert(sizeof(Sample) == 10 && sizeof(Result) == 9, "struct layout must match voltify.asm");

extern "C" void Voltify_Init();
extern "C" void Voltify_Process(const Sample* s, Result* r);

static const unsigned short HTTP_PORT = 8080;

struct Live {
    std::mutex m;
    Sample s{};
    Result r{};
    bool have = false;
    unsigned long long count = 0;
    ULONGLONG lastTick = 0;
    std::string source = "starting";
    std::string note = "starting";
};
static Live g_live;
static std::atomic<bool> g_run{true};

static void setNote(const std::string& n) {
    std::lock_guard<std::mutex> lk(g_live.m);
    g_live.note = n;
}

// Only the reader thread calls this (the assembly keeps its filter state in globals).
static void publish(const Sample& s) {
    Result r{};
    Voltify_Process(&s, &r);
    std::lock_guard<std::mutex> lk(g_live.m);
    g_live.s = s;
    g_live.r = r;
    g_live.have = true;
    g_live.count++;
    g_live.lastTick = GetTickCount64();
}

// ---------- serial input ----------

static bool parseLine(const char* line, Sample& s) {
    unsigned mv, adc, present, flags;
    int ma, t10;
    if (std::sscanf(line, "S,%u,%u,%d,%d,%u,%u", &mv, &adc, &ma, &t10, &present, &flags) != 6) return false;
    if (mv > 8000 || adc > 8000 || ma < -4095 || ma > 4095 || t10 < -32768 || t10 > 32767 || present > 1 || flags > 255) return false;
    s.mv = (unsigned short)mv;
    s.mv_adc = (unsigned short)adc;
    s.ma = (short)ma;
    s.t10 = (short)t10;
    s.present = (unsigned char)present;
    s.flags = (unsigned char)flags;
    return true;
}

static void serialLoop(std::string port) {
    const std::string path = "\\\\.\\" + port;
    while (g_run) {
        HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            setNote("cannot open " + port + " (wrong port, or Serial Monitor is open). Retrying");
            Sleep(2000);
            continue;
        }
        DCB dcb = {};
        dcb.DCBlength = sizeof(dcb);
        GetCommState(h, &dcb);
        dcb.BaudRate = CBR_115200;
        dcb.ByteSize = 8;
        dcb.Parity = NOPARITY;
        dcb.StopBits = ONESTOPBIT;
        SetCommState(h, &dcb);
        COMMTIMEOUTS to = {};
        to.ReadIntervalTimeout = MAXDWORD;
        to.ReadTotalTimeoutMultiplier = MAXDWORD;
        to.ReadTotalTimeoutConstant = 100;
        SetCommTimeouts(h, &to);

        setNote("opened " + port + ", waiting for Arduino data");
        Sleep(2000);  // the Uno resets when the port opens
        PurgeComm(h, PURGE_RXCLEAR);
        Voltify_Init();

        std::string buf;
        char chunk[256];
        while (g_run) {
            DWORD n = 0;
            if (!ReadFile(h, chunk, sizeof(chunk), &n, nullptr)) break;  // cable pulled
            if (n == 0) continue;
            buf.append(chunk, n);
            size_t nl;
            while ((nl = buf.find('\n')) != std::string::npos) {
                std::string line = buf.substr(0, nl);
                buf.erase(0, nl + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                Sample s{};
                if (parseLine(line.c_str(), s)) publish(s);
            }
            if (buf.size() > 512) buf.clear();
        }
        CloseHandle(h);
        setNote("serial link lost on " + port + ". Retrying");
        Sleep(1000);
    }
}

// ---------- simulation (no hardware needed) ----------
// 90 s loop: 8 s no cell, 70 s charging with taper, 12 s full.

static void simLoop() {
    using clk = std::chrono::steady_clock;
    const auto t0 = clk::now();
    unsigned seed = 12345;
    auto rnd = [&seed]() {
        seed = seed * 1103515245u + 12345u;
        return (int)((seed >> 16) & 0x7FFF);
    };
    Voltify_Init();
    setNote("simulation running");
    while (g_run) {
        const double t = std::fmod(std::chrono::duration<double>(clk::now() - t0).count(), 90.0);
        double mv, ma;
        int present = 1;
        if (t < 8.0) {
            present = 0;
            mv = 20;
            ma = 0;
        } else if (t < 78.0) {
            const double f = (t - 8.0) / 70.0;
            mv = 3500.0 + 700.0 * (1.0 - (1.0 - f) * (1.0 - f));
            ma = f < 0.8 ? 800.0 : 800.0 - (f - 0.8) / 0.2 * 780.0;
        } else {
            mv = 4195;
            ma = 15;
        }
        mv += (rnd() % 7) - 3;
        ma += (rnd() % 11) - 5;
        Sample s{};
        s.mv = (unsigned short)mv;
        s.mv_adc = (unsigned short)(mv / 2);
        s.ma = (short)ma;
        s.t10 = 0x7FFF;
        s.present = (unsigned char)present;
        publish(s);
        Sleep(200);
    }
}

// ---------- HTTP ----------

static std::string jsonData() {
    Sample s;
    Result r;
    bool have;
    unsigned long long count;
    ULONGLONG last;
    std::string src, note;
    {
        std::lock_guard<std::mutex> lk(g_live.m);
        s = g_live.s;
        r = g_live.r;
        have = g_live.have;
        count = g_live.count;
        last = g_live.lastTick;
        src = g_live.source;
        note = g_live.note;
    }
    const long long age = have ? (long long)(GetTickCount64() - last) : -1;
    const char* status = !have ? "waiting" : (age > 3000 ? "lost" : "ok");
    if (have && age > 3000)
        note = "no data for " + std::to_string(age / 1000) + " s, check cable and Arduino";
    char b[1024];
    std::snprintf(b, sizeof(b),
                  "{\"status\":\"%s\",\"age\":%lld,\"samples\":%llu,\"present\":%u,\"mv\":%u,\"mv_adc\":%u,\"ma\":%d,"
                  "\"avg_mv\":%u,\"avg_ma\":%d,\"soc\":%u,\"state\":%u,\"minutes\":%u,\"cutoff\":%u,"
                  "\"source\":\"%.80s\",\"note\":\"%.120s\"}",
                  status, age, count, (unsigned)s.present, (unsigned)s.mv, (unsigned)s.mv_adc, (int)s.ma,
                  (unsigned)r.avg_mv, (int)r.avg_ma, (unsigned)r.soc, (unsigned)r.state, (unsigned)r.minutes,
                  (unsigned)r.cutoff, src.c_str(), note.c_str());
    return b;
}

static void sendAll(SOCKET c, const char* p, size_t n) {
    while (n > 0) {
        const int k = send(c, p, (int)n, 0);
        if (k <= 0) return;
        p += k;
        n -= (size_t)k;
    }
}

static void respond(SOCKET c, const char* status, const char* type, const std::string& body) {
    char head[256];
    const int hl = std::snprintf(head, sizeof(head),
                                 "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
                                 "Cache-Control: no-store\r\nConnection: close\r\n\r\n",
                                 status, type, body.size());
    sendAll(c, head, (size_t)hl);
    sendAll(c, body.data(), body.size());
}

static void handleClient(SOCKET c) {
    DWORD tmo = 2000;
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tmo, sizeof(tmo));
    char req[2048];
    const int n = recv(c, req, sizeof(req) - 1, 0);
    if (n > 0) {
        req[n] = 0;
        if (std::strncmp(req, "GET ", 4) != 0) {
            respond(c, "405 Method Not Allowed", "text/plain", "GET only");
        } else {
            const char* p = req + 4;
            const char* e = p;
            while (*e && *e != ' ' && *e != '?' && *e != '\r' && *e != '\n') e++;
            const std::string path(p, (size_t)(e - p));
            if (path == "/" || path == "/index.html")
                respond(c, "200 OK", "text/html; charset=utf-8", DASHBOARD_HTML);
            else if (path == "/data")
                respond(c, "200 OK", "application/json", jsonData());
            else
                respond(c, "404 Not Found", "text/plain", "not found");
        }
    }
    shutdown(c, SD_BOTH);
    closesocket(c);
}

// ---------- console ----------

static const char* stateName(unsigned s) {
    static const char* n[] = {"NO CELL", "IDLE", "CHARGING", "DISCHARGING", "FULL"};
    return s < 5 ? n[s] : "?";
}

static void statusLoop() {
    while (g_run) {
        Sample s;
        Result r;
        bool have;
        std::string src, note;
        {
            std::lock_guard<std::mutex> lk(g_live.m);
            s = g_live.s;
            r = g_live.r;
            have = g_live.have;
            src = g_live.source;
            note = g_live.note;
        }
        char line[160];
        if (have)
            std::snprintf(line, sizeof(line), "%s | %u mV (avg %u) | %d mA | SOC %u%% | %s | %u min", src.c_str(),
                          (unsigned)s.mv, (unsigned)r.avg_mv, (int)r.avg_ma, (unsigned)r.soc, stateName(r.state),
                          (unsigned)r.minutes);
        else
            std::snprintf(line, sizeof(line), "%s", note.c_str());
        std::printf("\r%-110s", line);
        std::fflush(stdout);
        Sleep(1000);
    }
}

static bool allDigits(const std::string& s) {
    if (s.empty()) return false;
    for (char ch : s)
        if (ch < '0' || ch > '9') return false;
    return true;
}

int main() {
    std::printf("VOLTIFY\n");
    std::printf("Arduino COM port (for example 3 or COM3). Press Enter for simulation: ");
    char in[64] = {0};
    if (!std::fgets(in, sizeof(in), stdin)) in[0] = 0;
    std::string port;
    for (char* p = in; *p; ++p)
        if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') port += (char)std::toupper((unsigned char)*p);

    bool sim = port.empty();
    if (!sim) {
        if (allDigits(port)) port = "COM" + port;
        if (port.size() < 4 || port.compare(0, 3, "COM") != 0 || !allDigits(port.substr(3))) {
            std::printf("Invalid port name.\n");
            return 1;
        }
    }
    g_live.source = sim ? "simulation" : ("serial " + port);

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::printf("WSAStartup failed.\n");
        return 1;
    }
    SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    BOOL yes = TRUE;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof(yes));
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons(HTTP_PORT);
    if (bind(ls, (sockaddr*)&a, sizeof(a)) != 0 || listen(ls, 16) != 0) {
        std::printf("Cannot listen on port %u (already in use?).\n", (unsigned)HTTP_PORT);
        return 1;
    }

    std::printf("\nDashboard on this PC:  http://localhost:%u\n", (unsigned)HTTP_PORT);
    char host[256];
    if (gethostname(host, sizeof(host)) == 0) {
        addrinfo hints{};
        hints.ai_family = AF_INET;
        addrinfo* res = nullptr;
        if (getaddrinfo(host, nullptr, &hints, &res) == 0) {
            for (addrinfo* p = res; p; p = p->ai_next) {
                char ip[64];
                const sockaddr_in* sa = (const sockaddr_in*)p->ai_addr;
                if (inet_ntop(AF_INET, (void*)&sa->sin_addr, ip, sizeof(ip)))
                    std::printf("Other devices (same Wi-Fi/network):  http://%s:%u\n", ip, (unsigned)HTTP_PORT);
            }
            freeaddrinfo(res);
        }
    }
    std::printf("Close this window to stop.\n\n");

    if (sim)
        std::thread(simLoop).detach();
    else
        std::thread(serialLoop, port).detach();
    std::thread(statusLoop).detach();

    for (;;) {
        SOCKET c = accept(ls, nullptr, nullptr);
        if (c == INVALID_SOCKET) continue;
        std::thread(handleClient, c).detach();
    }
}
