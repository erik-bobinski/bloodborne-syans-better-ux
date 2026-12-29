.intel_syntax noprefix
.globl switches
.section .switches, "ax"
switches:  .zero 16
.text
.globl s_active, s_next, s_line, s_decide, o_ItemPopup, o_DisplayEnabled, o_ReturnAction
.globl s_bought, s_given, s_picked, s_tabs, s_sort, s_panel, s_second, o_LoadSlot
s_active:  mov rdx, r15                       # the HUD object (HUD update)
           jmp hud_active
s_next:    vmovss xmm0, dword ptr [rbp-0x424] # the frame's time (HUD dialog update)
           jmp next_pressed
s_line:    mov rdi, r14                       # the popup's line list, page and item
           mov rsi, qword ptr [rbp-0x1670]
           lea rdx, [rbp-0x1ac8]
           call popup_line
           mov r14, rax
           lea rdi, [rbp-0x1a50]
           jmp g_AfterLine
s_decide:  mov edi, dword ptr [r15+0x2068]     # the item's place in the inventory, as the game reads it here
           test edi, edi
           js 1f
           lea rax, [rip+line_text]           # the popup lets every line but Discard run only for
           cmp rax, qword ptr [rbp-0xa8]      # usable items; ours runs for all
           jne 1f
           add rsp, 8                         # not back to the check: straight to where a line runs
           jmp g_RunLine
1:         ret
o_ItemPopup:      push rbp
                  mov rbp, rsp
                  push r15
                  jmp g_ItemPopup6
o_DisplayEnabled: push rbp
                  mov rbp, rsp
                  push r15
                  jmp g_DisplayEnabled6
o_ReturnAction:   push rbp
                  mov rbp, rsp
                  mov rdi, qword ptr [rdi+8]
                  jmp g_ReturnAction8
.macro added skip                                 # an item was added; eax: its place, or -1
           push rax
           mov edi, eax
           call picked_up
           pop rax
           cmp eax, -1                        # what stood here: go on further down unless it failed
           je 1f
           add qword ptr [rsp], \skip
1:         ret
.endm
s_picked:  added 0xa
s_given:   added 0x28
s_bought:  push rax
           mov edi, eax
           call picked_up
           pop rax
           cmp eax, -1                        # what stood here: go to 0x1b5c9eb if it failed
           jne 1f
           add qword ptr [rsp], 0x8d
1:         ret
s_tabs:    push rdi                           # the inventory's list of tabs (rsi) is filled in
           push rsi
           sub rsp, 8
           mov rdi, rsi
           call add_tab
           add rsp, 8
           pop rsi
           pop rdi
           push rbp
           mov rbp, rsp
           push r15
           jmp g_FillTabs6
s_sort:    mov r8, r12                        # the tab
           jmp sort_list
s_panel:   push rdi                           # the details of the item under the cursor; rdx: the tab
           push rsi
           push rdx
           mov rdi, rdx
           mov rsi, qword ptr [r15+0xad0]     # the page's tabs
           mov edx, dword ptr [rbp-0x1b0]     # the item's category
           call tab_for
           pop rdx
           pop rsi
           pop rdi
           mov rdx, rax
           jmp g_ShowDetails
s_second:  push rsi                           # has the item a second page of details; rdi: the tab
           mov rsi, qword ptr [r12+0xad0]
           mov edx, dword ptr [rbp-0x1a8]
           call tab_for
           pop rsi
           mov rdi, rax
           jmp g_SecondDetails
o_LoadSlot:       push rbp
                  mov rbp, rsp
                  push r15
                  jmp g_LoadSlot6
