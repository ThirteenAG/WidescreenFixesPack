.intel_syntax noprefix
.code32
.section .text
.global dialog_wrapper
# Mode byte: 0=framed window, 1=exclusive, 2=borderless fullscreen,
# 4=borderless window. Only bit 0 is native exclusive fullscreen.
# While editing, the original field is treated as a native boolean.
dialog_wrapper:
 push ebp
 mov ebp,esp
 push ebx
 push esi
 push edi
 call 1f
1: pop ebx
 sub ebx, 0xf000 + (1b-dialog_wrapper)
 mov edi,[ebp+8]
 mov eax,[ebp+12]
 cmp eax,0x110
 je init_dialog
 cmp eax,0x111
 jne forward
 mov eax,[ebp+16]
 # Match only BN_CLICKED (HIWORD == 0).
 cmp eax,1
 je save_dialog
 cmp eax,2
 je save_dialog
 cmp eax,0x410
 je fullscreen_borderless_click
 cmp eax,0x411
 je windowed_borderless_click
 cmp eax,0x3ec
 je native_sync
 cmp eax,0x402
 je native_sync
 jmp forward
fullscreen_borderless_click:
 push 0x410
 call get_check
 cmp eax,1
 jne fullscreen_update
 push 1
 push 0x3ec
 call set_check
fullscreen_update:
 # Invoke the existing Fullscreen handler with genuine control ID / HWND.
 push 0x3ec
 push edi
 call [ebx+0x40f8]
 push eax
 push 0x3ec
 push 0x111
 push edi
 lea eax,[ebx+0x1550]
 call eax
 jmp sync_result
windowed_borderless_click:
 call sync_controls
 mov eax,1
 jmp done
native_sync:
 call native
sync_result:
 push eax
 call sync_controls
 pop eax
 jmp done
save_dialog:
 # IDOK saves immediately; IDCANCEL compares with the persisted record.
 call encode_mode
 cmp dword ptr [ebp+16],1
 je forward
 call native
 # If native cancel prompt keeps the dialog open, restore the editing boolean.
 push eax
 push 0x3ec
 call get_check
 and eax,1
 mov [ebx+0x5031],al
 pop eax
 jmp done
init_dialog:
 xor esi,esi
 cmp byte ptr [ebx+0x5019],0
 je init_native
 movzx esi,byte ptr [ebx+0x5031]
 cmp esi,2
 jne init_windowed
 mov byte ptr [ebx+0x5031],1
 jmp init_native
init_windowed:
 cmp esi,4
 jne init_native
 mov byte ptr [ebx+0x5031],0
init_native:
 call native
 push eax
 cmp esi,2
 jne init_not_bfs
 push 1
 push 0x3ec
 call set_check
 mov byte ptr [ebx+0x5031],1
init_not_bfs:
 xor eax,eax
 cmp esi,2
 sete al
 push eax
 push 0x410
 call set_check
 xor eax,eax
 cmp esi,4
 sete al
 push eax
 push 0x411
 call set_check
 lea eax,[ebx+0x1370]
 call eax
 call sync_controls
 pop eax
 jmp done
forward:
 call native
done:
 pop edi
 pop esi
 pop ebx
 pop ebp
 ret 16
native:
 push [ebp+20]
 push [ebp+16]
 push [ebp+12]
 push [ebp+8]
 lea eax,[ebx+0x1550]
 call eax
 ret
sync_controls:
 push 0x3ec
 call get_check
 cmp eax,1
 jne sync_windowed
 push 0
 push 0x411
 call set_check
 push 0
 jmp enable_bw
sync_windowed:
 push 0
 push 0x410
 call set_check
 push 1
enable_bw:
 # Stack: enabled flag. EnableWindow(GetDlgItem(dialog, ID), flag).
 push 0x411
 push edi
 call [ebx+0x40f8]
 push eax
 call [ebx+0x40e0]
 ret
encode_mode:
 push 0x3ec
 call get_check
 cmp eax,1
 jne encode_windowed
 push 0x410
 call get_check
 cmp eax,1
 sete al
 inc al
 mov [ebx+0x5031],al
 ret
encode_windowed:
 push 0x411
 call get_check
 cmp eax,1
 sete al
 shl al,2
 mov [ebx+0x5031],al
 ret
get_check:
 mov eax,[esp+4]
 push 0
 push 0
 push 0xf0
 push eax
 push edi
 call [ebx+0x40e8]
 ret 4
set_check:
 mov eax,[esp+4]
 mov edx,[esp+8]
 push 0
 push edx
 push 0xf1
 push eax
 push edi
 call [ebx+0x40e8]
 ret 8
