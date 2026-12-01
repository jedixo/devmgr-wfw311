; dment.asm - DEVMGR.386: DDB, control dispatch, service hooks and wrappers (cdecl).
        bits 32

%macro VxDCall 1
        int 20h
        dd %1
%endmacro

VPICD_Virtualize_IRQ        equ 00030001h
VPICD_Get_IRQ_Complete_Status equ 0003000Bh
VDMAD_Virtualize_Channel    equ 00040001h
Map_Flat                    equ 0001001Ch
Hook_Device_Service         equ 00010090h
Install_Mult_IO_Handlers    equ 00010095h
Install_IO_Handler          equ 00010096h
Get_VMM_Version             equ 00010000h

segment _LTEXT public class=CODE use32 align=16
segment _LDATA public class=CODE use32 align=16

extern _dm_crit_init
extern _dm_api
extern _dm_irq
extern _dm_dma
extern _dm_io

segment _LDATA
global DEVMGR_DDB
global _dm_ddb
DEVMGR_DDB:
_dm_ddb:
        dd 0                    ; next: VMM links the devices in initialization order
        dw 030Ah                ; SDK version
        dw 3F36h                ; device id (PM API: INT 2Fh AX=1684h)
        db 1, 0                 ; version 1.0
        dw 0                    ; flags
        db 'DEVMGR  '           ; name
        dd 00000001h            ; init order: right after VMM, to see every device's calls
        dd Control
        dd 0, Api               ; no V86 API; PM API
        dd 0, 0
        dd 0
        dd 0, 0

old_irq dd 0
old_dma dd 0
old_io  dd 0
old_mio dd 0

segment _LTEXT
; EAX = message, EBX = VM, EBP = client registers
Control:
        or eax, eax             ; Sys_Critical_Init
        jz .crit
        clc
        ret
.crit:  pushad
        cld
        call _dm_crit_init
        mov eax, VPICD_Virtualize_IRQ
        mov esi, h_irq
        VxDCall Hook_Device_Service
        jc .n1
        mov [old_irq], esi
.n1:    mov eax, VDMAD_Virtualize_Channel
        mov esi, h_dma
        VxDCall Hook_Device_Service
        jc .n2
        mov [old_dma], esi
.n2:    mov eax, Install_IO_Handler
        mov esi, h_io
        VxDCall Hook_Device_Service
        jc .n3
        mov [old_io], esi
.n3:    mov eax, Install_Mult_IO_Handlers
        mov esi, h_mio
        VxDCall Hook_Device_Service
        jc .n4
        mov [old_mio], esi
.n4:    popad
        clc
        ret

; the hooks: the service is called, then its result (carry) noted with the caller's address
; VPICD_Virtualize_IRQ: EDI -> VID
h_irq:  call [old_irq]
        pushfd
        pushad
        cld
        mov eax, [esp+36]       ; the caller's return address
        mov ecx, [esp+32]       ; flags
        push ecx
        push eax
        push edi
        call _dm_irq
        add esp, 12
        popad
        popfd
        ret

; VDMAD_Virtualize_Channel: EAX = channel, ESI = callback
h_dma:  push eax
        call [old_dma]
        pushfd
        pushad
        cld
        mov eax, [esp+4]        ; ESI: the callback
        or eax, eax
        jnz .cb
        mov eax, [esp+40]       ; none: the caller
.cb:    mov ecx, [esp+32]
        mov edx, [esp+36]       ; channel
        push ecx
        push eax
        push edx
        call _dm_dma
        add esp, 12
        popad
        popfd
        lea esp, [esp+4]        ; flags and registers kept
        ret

; Install_IO_Handler: EDX = port, ESI = handler
h_io:   call [old_io]
        pushfd
        pushad
        cld
        mov eax, [esp+4]        ; ESI: the handler
        mov ecx, [esp+32]
        push ecx
        push eax
        push edx
        call _dm_io
        add esp, 12
        popad
        popfd
        ret

; Install_Mult_IO_Handlers: EDI -> count (word), then port (word), handler (dword) each
h_mio:  pushad
        cld
        movzx ecx, word [edi]
        lea esi, [edi+2]
.next:  or ecx, ecx
        jz .done
        push ecx
        push eax
        movzx edx, word [esi]
        mov eax, [esi+2]        ; its handler
        push dword 0            ; flags: taken as accepted
        push eax
        push edx
        call _dm_io
        add esp, 12
        pop eax
        pop ecx
        add esi, 6
        dec ecx
        jmp .next
.done:  popad
        jmp [old_mio]

; PM API: EBX = VM, EBP = client registers -> dm_api(client, linear of ES:DI)
Api:    pushad
        cld
        mov ax, 3800h           ; client ES : client EDI
        VxDCall Map_Flat
        push eax
        push ebp
        call _dm_api
        add esp, 8
        popad
        ret

; u32 vpicd_status(u32 irq): bits 0-15 the IRQ's complete status, bit 31 virtualized by a VxD
global _vpicd_status
_vpicd_status:
        mov eax, [esp+4]
        xor ecx, ecx
        VxDCall VPICD_Get_IRQ_Complete_Status
        mov eax, ecx
        jnc .free
        bts eax, 31
.free:  ret

; u32 pci_read(u32 address): configuration mechanism 1
global _pci_read
_pci_read:
        pushfd
        cli
        mov dx, 0CF8h
        mov eax, [esp+8]
        out dx, eax
        mov dx, 0CFCh
        in eax, dx
        push eax
        mov dx, 0CF8h
        xor eax, eax
        out dx, eax
        pop eax
        popfd
        ret

; u32 cpu_info(u32 *out): CPUID 0 / 1 and the brand string; 0 = no CPUID
global _cpu_id
_cpu_id:                        ; (leaf, u32 out[4])
        push ebx
        push edi
        mov eax, [esp+12]
        mov edi, [esp+16]
        cpuid
        mov [edi], eax
        mov [edi+4], ebx
        mov [edi+8], ecx
        mov [edi+12], edx
        pop edi
        pop ebx
        ret

global _has_cpuid
_has_cpuid:
        pushfd
        pop eax
        mov ecx, eax
        xor eax, 200000h
        push eax
        popfd
        pushfd
        pop eax
        push ecx
        popfd
        xor eax, ecx
        shr eax, 21
        and eax, 1
        ret
