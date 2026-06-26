use16
org 0x7C00
start:
mov ax, cs
mov ds, ax
mov ss, ax
mov sp, start
mov ah, 0x0e
mov al, 'H'
int 0x10
mov al, 'e'
int 0x10

mov al, 'l'
int 0x10
int 0x10
mov al, 'o'
int 0x10

input_from_user: ;функция для выбора цвета пользователем
mov si, str1
call print_string
mov ah, 0x00
int 0x16
cmp al, '1'
jne blue
mov byte [color], 0x2
jmp load_kernel
blue:
cmp al, '2'
jne red
mov byte [color], 0x1
jmp load_kernel
red:
cmp al, '3'
jne yellow
mov byte [color], 0x4
jmp load_kernel
yellow:
cmp al, '4'
jne gray
mov byte [color], 0xe
jmp load_kernel
gray:
cmp al, '5'
jne white
mov byte [color], 0x8
jmp load_kernel
white:
cmp al, '6'
jne end_of_input
mov byte [color], 0xf
jmp load_kernel
end_of_input:
jmp input_from_user


load_kernel:
mov dl, 1
mov dh, 0
mov ch, 0
mov cl, 1
mov al, 18  ; quantity of sectors
mov bx, 0x1000
mov es, bx
xor bx, bx
mov ah, 0x02
int 0x13 ; loading kernel in 0x10000
mov dl, 1
mov dh, 1
mov ch, 0
mov cl, 1
mov al, 18  ; quantity of sectors
mov bx, 0x1000
mov es, bx
mov bx, 9216
mov ah, 0x02
int 0x13 ; loading kernel in 0x19216


cli
lgdt [gdt_info]
in al, 0x92
or al, 2
out 0x92, al
mov eax, cr0
or al, 1
mov cr0, eax
jmp 0x8:protected_mode

use32
protected_mode:
mov ax, 0x10
mov es, ax
mov ds, ax
mov ss, ax
mov esp, 0x90000
mov ebp, esp
call 0x10000

inf_loop:
jmp inf_loop

print_string:
pusha
.next_char:
mov al, [ds:si]
inc si
test al, al
jz end_of_print
mov ah, 0x0e
;mov bh, 0
;mov bl, 0x07
int 0x10
jmp .next_char
end_of_print:
popa
ret

times (512 - ($ - start) - (end_of_load - str1)) db 0
str1 db 13,10, \
        "Select the color of the letters in the console:", 13,10, \
        "1.green", 13,10, \
        "2.blue", 13,10, \
        "3.red", 13,10, \
        "4.yellow", 13,10, \
        "5.gray", 13,10, \
        "6.white", 0
color: db 0x00  ;0x7C00 + 479 = 0x7ddf
gdt:
db 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
db 0xff, 0xff, 0x00, 0x00, 0x00, 0x9A, 0xCF, 0x00
db 0xff, 0xff, 0x00, 0x00, 0x00, 0x92, 0xCF, 0x00
gdt_info:
dw gdt_info - gdt
dw gdt, 0
db 0x55, 0xAA
end_of_load:
