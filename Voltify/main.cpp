#include <iostream>
using namespace std;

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

extern "C" void Voltify_Init();
extern "C" void Voltify_Process(const Sample* s, Result* r);

int main() {
    Voltify_Init();
    Sample s = { 3700, 3700, 0, 0x7FFF, 1, 0 };
    Result r = {};
    Voltify_Process(&s, &r);
    cout << "first: " << r.avg_mv << endl;
    s.mv = 3800;
    for (int i = 1; i <= 8; i++) {
        Voltify_Process(&s, &r);
        cout << i << ": " << r.avg_mv << endl;
    }
    cout << sizeof(Sample) << " " << sizeof(Result) << " " << sizeof(void*) << endl;
    cin.get();
    return 0;
}