use32
org 0x10000
mov al, [0x7ddf]
mov [colour], al
mov edi, 0xb8000
mov esi, str_hello
call video_puts

infinite_loop:
hlt
jmp infinite_loop

video_puts:
mov al, [esi]
test al, al
jz video_puts_end
mov ah, [colour] ; The color of the symbol and the background. Possible options: 0x00 is
;black-on-black, 0x07 is lightgrey-on-black, 0x1F is white-on-blue
mov [edi], al
mov [edi+1], ah
add edi, 2
add esi, 1
jmp video_puts

video_puts_end:
ret
str_hello:
db "Welcome to HelloWorldOS (asm edition)!", 0
colour: db 0

