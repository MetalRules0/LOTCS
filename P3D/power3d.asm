
.386
.model flat, stdcall
option casemap :none   ; case sensitive

; #########################################################################

include C:\masm32\include\windows.inc
include C:\masm32\include\kernel32.inc
include C:\masm32\include\user32.inc
include C:\masm32\include\gdi32.inc
include C:\masm32\include\winmm.inc
include C:\masm32\m32lib\masm32.inc
include common.inc
include gda_layout.inc

includelib C:\masm32\lib\kernel32.lib
includelib C:\masm32\lib\user32.lib
includelib C:\masm32\lib\gdi32.lib
includelib C:\masm32\lib\winmm.lib
includelib C:\masm32\m32lib\masm32.lib


; #########################################################################




.data

szUnsetName db "Power3D Program",0
ALIGN 4
szDisplayName dd offset szUnsetName
CommandLine   dd 0
hWnd          dd 0
hInstance     dd 0
hBmp          dd 0
fntptr        dd 0
ThinkProc      dd 0
VideoProc     dd 0
DebugProc     dd 0
StartupProc   dd 0
str_misc_data dd 0
regsave       dd 0
raster_screen_width dd SCREEN_WIDTH ; used in fpu calculations
raster_screen_height dd SCREEN_HEIGHT 

ALIGN 4
TickCount dd 0
LastTime dd 0
TimePassed dd 0
Max_MS_Update dd 0
MSPerTick  dd 50
MaxTickUpdate dd 100
TickPerSecond dd 20
ReadyProc dd 0
Frame_Tick dd 0
MaxFrameTime dd 0
TimerStatus db 0
ALIGN 4

ChrSet label byte
include font8x8.inc
player_level DD 0

ALIGN 4

DEFAULT_X DD 0
DEFAULT_Y DD 0
DEFAULT_Z DD 0


GdaPtr        dd 0

szClassName   db "P3D_Class",0
ALIGN 4

scrdef        dd 00000042h

engineHeap      dd 0    
engineStatus    db 0
ALIGN 4
infotext      db "Power3D engine version 0.0.2", 0
discordlnk    db "Our Public Dicord server:", 0Dh, 0Ah, "https://discord.gg/tKYgqtpdcc", 0

ALIGN 4
keytable db 57h, 53h, 44h, 41h, 20h, 10h, 51h, 45h, 3Ah, 40h
ALIGN 4

fbfinal  dd 0
savebuf  dd 0
m0 dd 0
m1 dd 0
m2 dd 0
m3 dd 0
LC0 dd 1056964608
LC1 dd 1069547520

.code


LibMain proc hInstDLL:DWORD, reason:DWORD, unused:DWORD
LOCAL wc   :WNDCLASSEX
LOCAL Wtx  :DWORD
LOCAL Wty  :DWORD

szText LmTitle,"Power3D"

.if reason == DLL_PROCESS_ATTACH
push ebx
push esi
push edi
push 1
call timeBeginPeriod
call GetProcessHeap
test eax, eax
jz @allocerr
mov engineHeap, eax
push 1024
push 8
push eax
call HeapAlloc
test eax, eax
jz @allocerr
mov GdaPtr, eax
mov esi, eax
mov ebx, eax
add ebx, 32

mov edx, esi
add edx, 256

mov wc.cbSize,          sizeof WNDCLASSEX
mov wc.lpfnWndProc,    offset WndProc      
mov wc.cbClsExtra,    NULL
mov wc.cbWndExtra,     NULL
mov eax, CS_OWNDC
mov edx, CS_HREDRAW
or eax, edx
mov wc.style,            eax
mov eax,                 hInstDLL
mov wc.hInstance,    eax           
mov wc.hbrBackground,  COLOR_BTNFACE+1    
mov wc.lpszMenuName,   NULL
mov wc.lpszClassName,  offset szClassName  

push 500
push hInstDLL
call LoadIcon
mov wc.hIcon, eax

push IDC_ARROW
push NULL
call LoadCursor
mov wc.hCursor, eax
mov wc.hIconSm, 0


lea eax, wc
push eax
call RegisterClassEx

;================================
; Centre window at following size
;================================

push SM_CXSCREEN
call GetSystemMetrics

mov ebx, SCREEN_WIDTH
mov ecx, eax
call TopXY
mov Wtx, eax

push SM_CYSCREEN
call GetSystemMetrics


mov ebx, SCREEN_HEIGHT
mov ecx, eax
call TopXY
mov Wty, eax
mov ecx, SCREEN_WIDTH
mov edx, SCREEN_HEIGHT

push NULL
push hInstDLL
push NULL
push NULL
push edx
push ecx
push Wty
push Wtx
push 13107200
push szDisplayName
push offset szClassName
push WS_EX_OVERLAPPEDWINDOW
call CreateWindowEx
mov hWnd, eax
mov DWORD ptr [esi + 12], eax

push 600
push hInstDLL
call LoadMenu

push eax
push hWnd
call SetMenu

push SW_SHOWNORMAL
push hWnd
call ShowWindow

push hWnd
call UpdateWindow

mov eax, 1
pop edi
pop esi
pop ebx
ret

.else
ret
.endif

@allocerr:
szText ATTACHPROCESSERR,"Allocation Failed!"
invoke MessageBox,NULL,ADDR ATTACHPROCESSERR,addr LmTitle,MB_OK
xor eax, eax
pop edi
pop esi
pop ebx
ret

LibMain Endp




_SetWindowTitle proc C WindowTitle :DWORD

mov eax, WindowTitle
mov szDisplayName, eax
push eax
push hWnd
call SetWindowText
ret

_SetWindowTitle endp

_SetWindowIcon proc C WindowIcon :DWORD, IWidth :DWORD, IHeight :DWORD, SetLargeIcon :DWORD

push ebx

push LR_SHARED
push IHeight
push IWidth
push 1
push WindowIcon
push 0
call LoadImage

mov ebx, eax
mov eax, SetLargeIcon

test eax, eax
jz @SmallIcon
push ebx
push ICON_BIG
push WM_SETICON
push hWnd
call SendMessage

@SmallIcon:
push ebx
push ICON_SMALL
push WM_SETICON
push hWnd
call SendMessage

pop ebx
ret

_SetWindowIcon endp




_StartEngine proc
LOCAL tmp0 :DWORD
LOCAL tmp1 :DWORD
LOCAL tmp2 :DWORD
LOCAL tmp3 :DWORD

mov edx, GdaPtr
add edx, 320
mov str_misc_data, edx

call LoadDisplay


mov al, engineStatus
or al, 00000010b
mov engineStatus, al


;===================================
; Loop until PostQuitMessage is sent
;===================================

call RenderProc
call UpdateTimer

@lbl1:

EngineLoop:
mov regsave, ebx
mov ebx, str_misc_data

call IncrementTimer

push PM_REMOVE
push 0
push 0
push NULL
push ebx
call PeekMessage

test eax, eax
jz @lbl2

mov eax, DWORD ptr [ebx + 4]
cmp eax, WM_QUIT
je EndLoop

push ebx
call TranslateMessage

push ebx
call DispatchMessage

@lbl2:
call _GetFrameRate
cmp eax, MaxFrameTime
jb @SleepExec

; VIDEO LOOP
mov eax, VideoProc
mov ebx, regsave
call eax
mov regsave, ebx
call RenderProc

mov eax, TimePassed 
cmp eax, MSPerTick
jb @lbl3

; GAME LOOP

mov eax, ThinkProc
mov ebx, regsave
call eax
mov regsave, ebx

xor eax, eax
mov TimePassed, eax

@lbl3:
jmp EngineLoop

EndLoop:

xor ah, al
mov al, 1
ret

@SleepExec:
push 1
call Sleep
jmp @lbl3

_StartEngine endp










; #########################################################################


WndProc proc hWin :DWORD, uMsg :DWORD, wParam :DWORD, lParam :DWORD

.if uMsg == WM_COMMAND
;======== menu commands ========
.if wParam == 1000
invoke SendMessage,hWin,WM_SYSCOMMAND,SC_CLOSE,NULL
.elseif wParam == 1900
push MB_OK
push szDisplayName   ; in .data section
push offset infotext          ; in .data section
push hWin
call MessageBox
.elseif wParam == 1950
push MB_OK
push szDisplayName
push offset discordlnk
push hWin
call MessageBox
.elseif wParam == 1850
mov eax, DebugProc
call eax
.endif
;====== end menu commands ======

.elseif uMsg == WM_CLOSE
szText TheText,"Really Exit?"
invoke MessageBox,hWin,ADDR TheText,szDisplayName,MB_YESNO
.if eax == IDNO
ret
.endif
.elseif uMsg == WM_DESTROY
invoke PostQuitMessage,NULL
mov eax, 0
ret
;.elseif uMsg == WM_PAINT
;dd    push ebx
;       push esi
;       mov esi, GdaPtr
;      mov ebx, [esi + 80]
;     pop esi
;    invoke BeginPaint,hWin, esi
;   mov edx, eax
;  call RenderProc
; invoke EndPaint,hWin,ADDR Ps

;    pop ebx


.endif

push lParam
push wParam
push uMsg
push hWin
call DefWindowProc

ret
WndProc endp


LoadDisplay proc  ; WORKING DO NOT TOUCH


     push ebx
     push esi

     mov esi, GdaPtr
     mov ebx, esi
     add ebx, 32
  



mov ecx, 000FFFFFh ; 1 MB
mov edx, MEM_COMMIT
mov eax, MEM_RESERVE
or edx, eax
push PAGE_READWRITE
push edx
push ecx
push NULL
call VirtualAlloc
test eax, eax
jz allocfail
mov edi, eax
mov DWORD ptr [esi + 16], eax

push NULL
call CreateCompatibleDC
cmp eax, NULL
je noDIBfound
mov DWORD ptr [esi], eax

;
mov eax, 40
mov DWORD ptr [ebx], eax 
mov eax, SCREEN_WIDTH
mov DWORD ptr [ebx + 04h], eax
mov eax, SCREEN_HEIGHT
neg eax
mov DWORD ptr [ebx + 08h], eax
mov ax, 1
mov WORD ptr [ebx + 0Ch], ax
mov ax, 32
mov WORD ptr [ebx + 0Eh], ax
mov eax, 0
mov DWORD ptr [ebx + 10h], eax


mov eax, [esi]
push 0
push NULL
push offset fbfinal
push DIB_RGB_COLORS
push ebx
push eax
call CreateDIBSection
mov DWORD ptr [esi + 4], eax

push eax
mov ecx, [esi]
push ecx
call SelectObject

push hWnd
call GetDC
mov DWORD ptr [esi + 8], eax
mov edx, [esi]
mov ecx, scrdef
push ecx
push 0
push 0
push edx
push SCREEN_HEIGHT
push SCREEN_WIDTH
push 0
push 0
push eax
call BitBlt
mov ecx, [esi + 8]

mov eax, [esi + 16]

pop ebx
pop esi

ret

allocfail:
xor ebx, ebx
xor ax, ax
mov ds, ax
mov DWORD ptr [ebx], eax
ret
ret
ret
nop



gobackld:


mov al, engineStatus
or al, 8
mov engineStatus, al
  
  pop ebx
  pop esi

mov ecx, fbfinal
mov edx, [esi + 4]
ret

noDIBfound:

   pop ebx
   pop esi

ret

LoadDisplay endp         

_SetCoreProc Proc C funcptr :DWORD, functype :BYTE
mov al, functype
test al, al
jz @invalid
cmp al, 1
je @setthink
cmp al, 2
je @setrender
cmp al, 3
je @setdebug
cmp al, 4
je @setStartProc

@invalid:
mov eax, 0FFFFFFFFh
ret

@setthink:
mov eax, funcptr
mov ThinkProc, eax
xor eax, eax
ret

@setrender:

mov eax, funcptr
mov VideoProc, eax
xor eax, eax
ret

@setdebug:
mov eax, funcptr
mov DebugProc, eax
xor eax, eax
ret

@setStartProc:
mov eax, funcptr
mov StartupProc, eax
xor eax, eax
ret

_SetCoreProc endp



DrawSky proc skcolor :DWORD

push ebx
push edi
push esi
mov esi, GdaPtr
mov edi, [esi + 16]
mov eax, skcolor
pop esi
mov ecx, PIXEL_CNT
xor ebx, ebx
@lbl1:
mov DWORD ptr [ebx + edi], eax
add ebx, 4
loop @lbl1
pop edi
pop ebx
ret

DrawSky endp

; ########################################################################


TopXY proc 


shr ecx, 1      ; divide screen dimension by 2
shr ebx, 1      ; divide window dimension by 2
mov eax, ebx    ; copy window dimension into eax
sub ecx, eax    ; sub half win dimension from half screen dimension

mov eax, ecx

ret

TopXY endp

GetDisplay proc

push esi
mov esi, GdaPtr
mov eax, [esi + 16]
pop esi
ret

GetDisplay endp

; void *_GetFrameBuffer(void)
; Returns the pointer to the main video layer (SCREEN_WIDTH * SCREEN_HEIGHT dwords,
; 0FFRRGGBBh, top row first), or 0 before LoadDisplay has run. The C renderer
; draws straight into it.
_GetFrameBuffer proc C

mov eax, GdaPtr
test eax, eax
jz @F
mov eax, DWORD ptr [eax + VIDL1]
@@:
ret

_GetFrameBuffer endp

nop
nop
nop
nop




_GetSize_Zero proc _szptr :DWORD, _size :DWORD

push ebx
push edx
push esi

mov esi, _szptr
xor ecx, ecx
push eax
@lbl1:
mov edx, _size
@lbl2:
mov eax, DWORD ptr [esi] ; lodsd but for ebx
add esi, 4
test eax, eax ; check if zero
jnz @lbl3; declare success for 32 byte block
dec edx
jz @lbl4 ; failure if counter runs out, run away with ecx
jmp @lbl2

@lbl3:
add esi, 4
dec edx
jnz @lbl3
add ecx, 1
jmp @lbl1

@lbl4:


pop eax

pop esi
pop edx
pop ebx
ret

_GetSize_Zero endp

include setpixel.asm; 
include timer.asm;
include renderproc.asm;
include drawline.asm;
;include pushpolygon.asm; no this trash sucks, dont use it
include draw_wire_polygon.asm
include iskeydown.asm
include sky.asm
include textapi.asm
;include draw.asm ; unfinished WIP (_Draw_Square / _Draw_Triangle_flat), nothing uses it. Triangles are rasterized by the C renderer (triangle.c)

NOP
NOP
NOP
NOP
NOP
NOP
NOP
NOP

; ########################################################################

end LibMain
