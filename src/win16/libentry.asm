; libentry.asm - library entry and WEP of the PADPORT Win16 libraries (PADPORT.DRV, PADHOOK.DLL)
        bits 16

extern LOCALINIT

segment _DATA public class=DATA align=2
; instance handle of the library (the settings dialog of PADPORT.DRV needs it)
global G_HINST
G_HINST dw 0

group DGROUP _DATA

segment _TEXT public class=CODE align=16

; Windows calls the entry of a library once: DI = instance, DS = data segment,
; CX = heap size, ES:SI = command line. AX <> 0: loaded.
..start:
global LIBENTRY
LIBENTRY:
        mov [G_HINST wrt DGROUP], di
        jcxz .noheap
        ; LocalInit(0, 0, cx): local heap for the edit controls of dialogs
        xor ax, ax
        push ax
        push ax
        push cx
        call far LOCALINIT
        or ax, ax
        jz .fail
.noheap:
        mov ax, 1
.fail:
        retf

; WEP(nExitType): Windows 3.1 calls it before freeing the library
global WEP
WEP:
        mov ax, 1
        retf 2
