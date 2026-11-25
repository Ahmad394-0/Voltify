.386
.model flat, C

.data
bufV   dw 8 dup(0)
bufI   dw 8 dup(0)
sumV   dw 0
sumI   dw 0
idx    dw 0
primed db 0
--Git Push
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
    mov ax, [esi]
    mov dx, [esi+4]
    call Filter8
    mov [edi], ax
    mov [edi+2], dx
    mov byte ptr [edi+7], 1
    ret
Voltify_Process ENDP

END