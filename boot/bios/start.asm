; El Torito no-emulation image or an installed MBR with the same stage 2.
org 0x7c00
bits 16
jmp short start
times 8-($-$$) db 0
dd 0
image_lba: dd 0
times 64-($-$$) db 0
start:
    cli
    xor ax,ax
    mov ds,ax
    mov es,ax
    mov ss,ax
    mov sp,0x7c00
    cld
    sti
    mov [drive],dl
    mov eax,[image_lba]
    inc eax
    mov [lba],eax
    mov bx,(finish-stage2)/2048
    cmp dword [image_lba],0
    jne .read
    ; MBR installation begins the payload at LBA 4.
    mov dword [lba],4
    mov word [count],4
.read:
    mov si,dap
    mov dl,[drive]
    mov ah,0x42
    int 0x13
    jc fail
    add word [segptr],128
    movzx eax,word [count]
    add [lba],eax
    dec bx
    jnz .read
    jmp 0:stage2
fail:
    mov ax,0x0e45
    int 0x10
    cli
    hlt
    jmp fail
drive: db 0
align 4
dap: db 16,0
count: dw 1
dw 0
segptr: dw 0x840
lba: dq 0
times 440-($-$$) db 0
times 510-($-$$) db 0
dw 0xaa55
times 2048-($-$$) db 0
stage2:
    ; BootInfo at 0x5000, VBE controller at 0x6000 and mode at 0x6200.
    xor ax,ax
    mov es,ax
    mov di,0x5000
    mov cx,2048
    rep stosw
    mov dword [0x5000],0x4f614552
    mov dword [0x5004],0x3153
    xor ebx,ebx
    mov di,0x5028
.map:
    mov eax,0xe820
    mov edx,0x534d4150
    mov ecx,24
    mov dword [di+20],1
    int 0x15
    jc .video
    cmp eax,0x534d4150
    jne fail
    inc dword [0x5024]
    add di,24
    cmp dword [0x5024],128
    jae .video
    test ebx,ebx
    jnz .map
.video:
    mov di,0x6000
    mov dword [di],'VBE2'
    mov ax,0x4f00
    int 0x10
    cmp ax,0x4f
    jne fail
    lds si,[0x600e]
.next:
    lodsw
    cmp ax,0xffff
    je fail
    mov cx,ax
    push ds
    push si
    push cx
    mov di,0x6200
    mov ax,0x4f01
    int 0x10
    pop cx
    pop si
    pop ds
    cmp ax,0x4f
    jne .next
    test byte [es:0x6200],0x80
    jz .next
    cmp word [es:0x6212],1024
    jne .next
    cmp word [es:0x6214],768
    jne .next
    cmp byte [es:0x6219],32
    jne .next
    xor ax,ax
    mov ds,ax
    mov bx,cx
    or bx,0x4000
    mov ax,0x4f02
    int 0x10
    cmp ax,0x4f
    jne fail
    mov eax,[0x6228]
    mov [0x5008],eax
    mov dword [0x5010],1024
    mov dword [0x5014],768
    movzx eax,word [0x6210]
    shr eax,2
    mov [0x5018],eax
    cmp byte [0x6220],0
    sete [0x501c]
    cli
    in al,0x92
    or al,2
    and al,0xfe
    out 0x92,al
    lgdt [gdtr]
    mov eax,cr0
    or eax,1
    mov cr0,eax
    jmp 8:pm
align 8
gdt: dq 0,0x00cf9a000000ffff,0x00cf92000000ffff,0x00af9a000000ffff
gdtr: dw $-gdt-1
dd gdt
bits 32
pm:
    mov ax,16
    mov ds,ax
    mov es,ax
    mov ss,ax
    cld
    xor eax,eax
    mov edi,0x1000000
    mov ecx,0x400000
    rep stosd
    mov esi,payload
    mov edi,0x1000000
    mov ecx,finish-payload
    rep movsb
    mov edi,0x1000
    mov ecx,2048
    rep stosd
    mov dword [0x1000],0x2003
    mov edi,0x2000
    mov eax,0x100003
    mov ecx,4
.pdpt:
    stosd
    add edi,4
    add eax,4096
    loop .pdpt
    mov edi,0x100000
    mov eax,0x83
    mov ecx,2048
.pages:
    stosd
    mov dword [edi],0
    add edi,4
    add eax,0x200000
    loop .pages
    mov eax,0x1000
    mov cr3,eax
    mov eax,0x620
    mov cr4,eax
    mov ecx,0xc0000080
    rdmsr
    or eax,0x100
    wrmsr
    mov eax,cr0
    and eax,0xfffffffb
    or eax,0x80000002
    mov cr0,eax
    jmp 24:lm
bits 64
lm:
    mov rsp,0x1fd0000
    mov edi,0x5000
    mov eax,0x1000000
    jmp rax
align 16
payload: incbin "out/kernel.bin"
times (2048-(($-stage2) % 2048)) % 2048 db 0
finish:
