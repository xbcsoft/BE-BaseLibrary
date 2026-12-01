;           Copyright Oliver Kowalke 2009.
;  Distributed under the Boost Software License, Version 1.0.
;  Originated from Treasure Box (TBox) library (tb_context_make / tb_context_jump).
;  Enhanced for BE-UI Coroutine (x86 context switch with SEHOP, TEB StackBase/Limit/DeallocationStack/FLS)

.386
.model flat, c

.code

tb_context_make proc 

    ; save the stack top to eax
    mov eax, [esp + 4]
    add eax, [esp + 8]
    mov ecx, eax

    ; reserve space for first argument(from) and seh item of context-function
    lea eax, [eax - 20]

    ; 16-align of the stack top address 
    and eax, -16

    ; reserve space for context-data on context-stack
    lea eax, [eax - 40]

    ; save top address of context stack as 'base'
    mov [eax + 12], ecx

    ; save bottom address of context-stack as 'limit'
    mov ecx, [esp + 4]
    mov [eax + 8], ecx

    ; save bottom address of context-stack as 'deallocation stack'
    mov [eax + 4], ecx

    ; set fiber-storage as zero
    xor ecx, ecx
    mov [eax], ecx

    ; context.ebx = func
    mov ecx, [esp + 12]
    mov [eax + 28], ecx

    ; context.eip = __entry
    mov ecx, __entry
    mov [eax + 36], ecx

    ; context.ebp = the address of label __end
    mov ecx, __end
    mov [eax + 32], ecx

    ; traverse current seh chain to get the last exception handler installed by Windows (SEHOP support)
    assume fs:nothing
    mov ecx, fs:[0h]
    assume fs:error

__walkchain:
    mov edx, [ecx]
    inc edx
    jz __found

    dec edx
    xchg edx, ecx
    jmp __walkchain

__found:
    mov ecx, [ecx + 4]
    mov [eax + 56], ecx

    mov ecx, 0ffffffffh
    mov [eax + 52], ecx

    lea ecx, [eax + 52]
    mov [eax + 16], ecx

    ret 

__entry:
    push ebp
    jmp ebx

__end:
    hlt

tb_context_make endp 


tb_context_jump proc 

    push ebp 
    push ebx
    push esi
    push edi

    assume fs:nothing
    mov edx, fs:[018h]
    assume fs:error

    ; save current seh exception list
    mov eax, [edx]
    push eax

    ; save current stack base
    mov eax, [edx + 04h]
    push eax

    ; save current stack limit
    mov eax, [edx + 08h]
    push eax

    ; save current deallocation stack
    mov eax, [edx + 0e0ch]
    push eax

    ; save fiber local storage
    mov eax, [edx + 010h]
    push eax

    ; save the old context(esp) directly into from_fiber->ctx
    mov eax, [esp + 44]
    mov [eax], esp

    ; switch to the new context(esp) and stack
    mov esp, [esp + 40]

    assume fs:nothing
    mov edx, fs:[018h]
    assume fs:error

    ; restore fiber local storage
    pop ecx
    mov [edx + 010h], ecx

    ; restore current deallocation stack
    pop ecx
    mov [edx + 0e0ch], ecx

    ; restore current stack limit
    pop ecx
    mov [edx + 08h], ecx

    ; restore current stack base
    pop ecx
    mov [edx + 04h], ecx

    ; restore current seh exception list
    pop ecx
    mov [edx], ecx

    ; restore registers of the new context
    pop edi 
    pop esi
    pop ebx 
    pop ebp

    ret

tb_context_jump endp 

end
