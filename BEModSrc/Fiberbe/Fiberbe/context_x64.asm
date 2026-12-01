;           Copyright Oliver Kowalke 2009.
;  Distributed under the Boost Software License, Version 1.0.
;  Originated from Treasure Box (TBox) library (tb_context_make / tb_context_jump).
;  Enhanced for BE-UI Coroutine (saves/restores XMM6-XMM15, TEB StackBase/Limit/DeallocationStack/FLS)

.code

; Stack layout at context pointer (rsp after saving):
;   [rsp + 0]    fiber (TEB 0x18)
;   [rsp + 8]    dealloc (TEB 0x1478)
;   [rsp + 16]   limit (TEB 0x10)
;   [rsp + 24]   base (TEB 0x08)
;   [rsp + 32]   xmm6  (16 bytes)
;   [rsp + 48]   xmm7  (16 bytes)
;   [rsp + 64]   xmm8  (16 bytes)
;   [rsp + 80]   xmm9  (16 bytes)
;   [rsp + 96]   xmm10 (16 bytes)
;   [rsp + 112]  xmm11 (16 bytes)
;   [rsp + 128]  xmm12 (16 bytes)
;   [rsp + 144]  xmm13 (16 bytes)
;   [rsp + 160]  xmm14 (16 bytes)
;   [rsp + 176]  xmm15 (16 bytes)
;   [rsp + 192]  r12
;   [rsp + 200]  r13
;   [rsp + 208]  r14
;   [rsp + 216]  r15
;   [rsp + 224]  rdi
;   [rsp + 232]  rsi
;   [rsp + 240]  rbx   (func)
;   [rsp + 248]  rbp   (__end)
;   [rsp + 256]  rip   (__entry or return address)
;   [rsp + 264]  shadow space (32 bytes, 16-aligned)

tb_context_make proc frame
    .endprolog

    ; stack top
    mov rax, rcx
    add rax, rdx

    ; reserve 32 bytes for shadow space, 16-byte align
    sub rax, 32
    and rax, -16

    ; reserve 264 bytes for context frame
    sub rax, 264

    ; context.rbx = func
    mov [rax + 240], r8

    ; save bottom address of context stack as 'limit' and 'deallocation stack'
    mov [rax + 16], rcx
    mov [rax + 8], rcx

    ; save top address of context stack as 'base'
    add rcx, rdx
    mov [rax + 24], rcx

    ; init fiber-storage to zero
    xor rcx, rcx
    mov [rax], rcx

    ; context.rip = __entry
    lea rcx, __entry
    mov [rax + 256], rcx

    ; context.rbp = __end
    lea rcx, __end
    mov [rax + 248], rcx

    ret

__entry:
    ; patch return address (__end) on stack
    push rbp

    ; jump to the context function entry(rip)
    jmp rbx

__end:
    hlt

tb_context_make endp


; @param to_ctx        the target context rsp (rcx)
; @param from_fiber    pointer to current Fiber whose first member is ctx (rdx)
tb_context_jump proc frame
    .endprolog

    ; save non-volatile integer registers
    push rbp
    push rbx
    push rsi
    push rdi
    push r15
    push r14
    push r13
    push r12

    ; reserve 160 bytes for XMM6-XMM15
    sub rsp, 160
    movups [rsp + 0],   xmm6
    movups [rsp + 16],  xmm7
    movups [rsp + 32],  xmm8
    movups [rsp + 48],  xmm9
    movups [rsp + 64],  xmm10
    movups [rsp + 80],  xmm11
    movups [rsp + 96],  xmm12
    movups [rsp + 112], xmm13
    movups [rsp + 128], xmm14
    movups [rsp + 144], xmm15

    ; load TIB
    mov r10, gs:[030h]

    ; save current stack base
    mov rax, [r10 + 08h]
    push rax

    ; save current stack limit
    mov rax, [r10 + 010h]
    push rax

    ; save current deallocation stack
    mov rax, [r10 + 01478h]
    push rax

    ; save fiber local storage
    mov rax, [r10 + 018h]
    push rax

    ; save old context(rsp) directly into from_fiber->ctx
    mov [rdx], rsp

    ; switch to new context(rsp) and stack
    mov rsp, rcx

    ; load TIB
    mov r10, gs:[030h]

    ; restore fiber local storage
    pop rax
    mov [r10 + 018h], rax

    ; restore deallocation stack
    pop rax
    mov [r10 + 01478h], rax

    ; restore stack limit
    pop rax
    mov [r10 + 010h], rax

    ; restore stack base
    pop rax
    mov [r10 + 08h], rax

    ; restore XMM6-XMM15
    movups xmm6,  [rsp + 0]
    movups xmm7,  [rsp + 16]
    movups xmm8,  [rsp + 32]
    movups xmm9,  [rsp + 48]
    movups xmm10, [rsp + 64]
    movups xmm11, [rsp + 80]
    movups xmm12, [rsp + 96]
    movups xmm13, [rsp + 112]
    movups xmm14, [rsp + 128]
    movups xmm15, [rsp + 144]
    add rsp, 160

    ; restore non-volatile integer registers
    pop r12
    pop r13
    pop r14
    pop r15
    pop rdi
    pop rsi
    pop rbx
    pop rbp

    ret

tb_context_jump endp

end
