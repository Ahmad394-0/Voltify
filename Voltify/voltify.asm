; Voltify processing core (MASM, 32-bit, flat model, C calling convention)
; Called from C++ as:  Voltify_Process(const Sample* s, Result* r)
;
; Sample (packed, 10 bytes)        Result (packed, 9 bytes)
;   +0 mv       (u16)                +0 avg_mv  (u16)
;   +2 mv_adc   (u16)                +2 avg_ma  (s16)
;   +4 ma       (s16)                +4 minutes (u16)
;   +6 t10      (s16)                +6 soc     (u8)
;   +8 present  (u8)                 +7 state   (u8)
;   +9 flags    (u8)                 +8 cutoff  (u8)

.386
.model flat, C

THR_MA       EQU 50
FULL_MV      EQU 4150
FULL_MA      EQU 100
LOW_MV       EQU 3000
HIGH_MV      EQU 4250
CAP_MAH      EQU 2000
MIN_PER_PCT  EQU CAP_MAH * 60 / 100

ST_NOCELL    EQU 0
ST_IDLE      EQU 1
ST_CHARGING  EQU 2
ST_DISCHARG  EQU 3
ST_FULL      EQU 4

.data
bufV   dw 8 dup(0)
bufI   dw 8 dup(0)
sumV   dw 0
sumI   dw 0
idx    dw 0
primed db 0
socTab dw 3000, 3450, 3600, 3680, 3730, 3770, 3830, 3900, 3980, 4080, 4200

.code
Voltify_Init PROC C
    mov primed, 0
    mov idx, 0
    mov sumV, 0
    mov sumI, 0
    ret
Voltify_Init ENDP

Filter8 PROC
    push ebx
    push esi
    push edi
    mov bx, ax
    mov di, dx
    cmp primed, 0
    jne short update
    xor esi, esi
    mov cx, 8
fill:
    mov bufV[esi*2], bx
    mov bufI[esi*2], di
    inc esi
    dec cx
    jnz fill
    mov ax, bx
    shl ax, 3
    mov sumV, ax
    mov ax, di
    shl ax, 3
    mov sumI, ax
    mov idx, 0
    mov primed, 1
    jmp short done
update:
    movzx esi, idx
    mov ax, sumV
    sub ax, bufV[esi*2]
    add ax, bx
    mov sumV, ax
    mov bufV[esi*2], bx
    mov ax, sumI
    sub ax, bufI[esi*2]
    add ax, di
    mov sumI, ax
    mov bufI[esi*2], di
    inc esi
    and esi, 7
    mov idx, si
done:
    mov ax, sumV
    shr ax, 3
    mov dx, sumI
    sar dx, 3
    pop edi
    pop esi
    pop ebx
    ret
Filter8 ENDP

Voltify_Process PROC C USES ebx esi edi, pS:DWORD, pR:DWORD
    mov esi, pS
    mov edi, pR

    cmp byte ptr [esi+8], 0
    jne cell_present

    ; no cell: restart the filter and clear the result
    mov primed, 0
    mov word ptr [edi], 0
    mov word ptr [edi+2], 0
    mov word ptr [edi+4], 0
    mov byte ptr [edi+6], 0
    mov byte ptr [edi+7], ST_NOCELL
    mov byte ptr [edi+8], 0
    jmp finish

cell_present:
    mov ax, [esi]
    mov dx, [esi+4]
    call Filter8
    mov [edi], ax
    mov [edi+2], dx

    ; cutoff flag: 0 ok, 1 undervoltage, 2 overvoltage
    movzx ebx, word ptr [edi]
    mov byte ptr [edi+8], 0
    cmp ebx, LOW_MV
    jae chk_high
    mov byte ptr [edi+8], 1
    jmp cut_done
chk_high:
    cmp ebx, HIGH_MV
    jbe cut_done
    mov byte ptr [edi+8], 2
cut_done:

    ; state of charge: linear interpolation in socTab (10 % per segment)
    cmp ebx, 3000
    jbe soc_zero
    cmp ebx, 4200
    jae soc_full
    xor esi, esi
find_seg:
    movzx eax, word ptr socTab[esi*2+2]
    cmp ebx, eax
    jbe got_seg
    inc esi
    jmp find_seg
got_seg:
    movzx edx, word ptr socTab[esi*2]
    sub eax, edx
    sub ebx, edx
    imul ebx, 10
    mov ecx, eax
    mov eax, ebx
    xor edx, edx
    div ecx
    mov ecx, esi
    imul ecx, 10
    add eax, ecx
    jmp soc_store
soc_zero:
    xor eax, eax
    jmp soc_store
soc_full:
    mov eax, 100
soc_store:
    mov [edi+6], al

    ; charge state from filtered current and voltage
    movzx ebx, word ptr [edi]
    movsx ecx, word ptr [edi+2]
    cmp ecx, THR_MA
    jge lb_pos
    cmp ecx, -THR_MA
    jle lb_dis
    cmp ebx, FULL_MV
    jae lb_full
    mov al, ST_IDLE
    jmp lb_set
lb_pos:
    cmp ecx, FULL_MA
    jge lb_chg
    cmp ebx, FULL_MV
    jae lb_full
lb_chg:
    mov al, ST_CHARGING
    jmp lb_set
lb_dis:
    mov al, ST_DISCHARG
    jmp lb_set
lb_full:
    mov al, ST_FULL
lb_set:
    mov [edi+7], al

    ; minutes to full (charging) or to empty (discharging)
    mov word ptr [edi+4], 0
    cmp al, ST_CHARGING
    je min_chg
    cmp al, ST_DISCHARG
    je min_dis
    jmp finish
min_chg:
    movzx edx, byte ptr [edi+6]
    mov eax, 100
    sub eax, edx
    jmp min_calc
min_dis:
    movzx eax, byte ptr [edi+6]
    neg ecx
min_calc:
    imul eax, MIN_PER_PCT
    xor edx, edx
    div ecx
    mov [edi+4], ax

finish:
    ret
Voltify_Process ENDP

END
