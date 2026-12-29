.intel_syntax noprefix
.text
.globl s_facing, s_speed, s_turn, s_effect
s_facing:                                     # rbx: the controller; about to be told to face the target
           sub rsp, 8
           mov rdi, rbx
           call sprinting
           add rsp, 8
           test eax, eax
           jne 1f
           cmp byte ptr [rbx+0x245], 0        # what stood here
           ret
1:         cmp byte ptr [rbx+0x245], 0
           jne 2f
           mov byte ptr [rbx+0x245], 1
           mov rax, qword ptr [rbx+0x1c8]     # a change of mode: as the game does it
           test rax, rax
           je 2f
           mov dword ptr [rax+0x194], 0
2:         add qword ptr [rsp], 0x2c          # past the line that sets it
           ret
s_speed:   cmp rdi, qword ptr [rip+S]         # xmm0: a character's turning speed; rdi: the character
           jne 1f
           vmovss xmm1, dword ptr [rip+S+8]
           vmaxss xmm0, xmm0, xmm1
           vxorps xmm2, xmm2, xmm2
           vucomiss xmm1, xmm2
           jae 1f
           vmovaps xmm0, xmm2                 # hold
1:         vmulss xmm0, xmm0, dword ptr [rip+g_Radian] # what stood here
           ret
s_turn:    mov rdi, qword ptr [r13+8]         # the value TurnAngle for the script of a character (r13+8)
           sub rsp, 8
           call turn_angle
           add rsp, 8
           vmovss dword ptr [rbp-0x130], xmm0
           ret
s_effect:  push rax                           # has a character (rbx) this special effect (eax); rcx: his list of them
           mov rdi, rbx
           mov esi, eax
           call no_jump
           mov ecx, eax
           pop rax
           test ecx, ecx
           mov ecx, 0
           jne 1f
           mov rcx, qword ptr [rbx+0x1c8]
1:         ret
