; ============================================================
;  zhar.asm - компилятор языка Zhar 1.0
;  FASM, x86-64, Windows. Без CRT, без линкера.
;  .zhar -> .asm (FASM) -> PE64
; ============================================================

format PE64 console
entry start

GENERIC_READ          = 0x80000000
GENERIC_WRITE         = 0x40000000
CREATE_ALWAYS         = 2
OPEN_EXISTING         = 3
FILE_ATTRIBUTE_NORMAL = 0x80

; --- коды типов ---
TY_INT   = 0
TY_BOOL  = 1
TY_STR   = 2
TY_VOID  = 3
TY_FLOAT = 4
TY_USER  = 16
TY_ARR   = 256
MAX_PARAMS = 16

section '.text' code readable executable

start:
        sub     rsp, 40
        call    get_args
        call    read_source
        call    init_compiler
        call    emit_prelude
        call    next_token
        call    parse_program
        call    emit_postlude
        call    write_output
        xor     ecx, ecx
        call    [ExitProcess]

; ------------------------------------------------------------
init_compiler:
        mov     qword [out_len], 0
        lea     rax, [out_buf]
        mov     [out_base], rax
        mov     qword [g_count], 0
        mov     qword [fn_count], 0
        mov     qword [ty_count], 0
        mov     qword [m_count], 0
        mov     qword [obj_count], 0
        mov     qword [arr_count], 0
        mov     qword [loop_sp], 0
        mov     qword [super_flag], 0
        mov     qword [str_count], 0
        mov     qword [str_pool_len], 0
        mov     qword [label_id], 0
        mov     qword [lbl_sp], 0
        mov     qword [line_no], 1
        mov     qword [cur_fn], -1
        mov     qword [cur_is_method], 0
        mov     qword [cur_type], -1
        mov     qword [loc_count], 0
        mov     qword [frame_slots], 0
        mov     qword [pk_valid], 0
        mov     qword [tok_kind], 0
        mov     qword [fn_len], 0
        mov     qword [eval_depth], 0
        mov     qword [cur_ret_type], 3
        mov     qword [cur_ret_lbl], 0
        mov     qword [param_n], 0
        ret

; ------------------------------------------------------------
;  get_args
; ------------------------------------------------------------
get_args:
        sub     rsp, 40
        call    [GetCommandLineA]
        mov     rsi, rax
        mov     al, [rsi]
        cmp     al, '"'
        je      .quoted
.notq:
        mov     al, [rsi]
        test    al, al
        jz      .usage
        cmp     al, ' '
        je      .skipsp
        cmp     al, 9
        je      .skipsp
        inc     rsi
        jmp     .notq
.quoted:
        inc     rsi
.qloop:
        mov     al, [rsi]
        test    al, al
        jz      .usage
        cmp     al, '"'
        je      .afterq
        inc     rsi
        jmp     .qloop
.afterq:
        inc     rsi
.skipsp:
        mov     al, [rsi]
        test    al, al
        jz      .usage
        cmp     al, ' '
        je      .sp1
        cmp     al, 9
        je      .sp1
        jmp     .arg1
.sp1:
        inc     rsi
        jmp     .skipsp
.arg1:
        lea     rdi, [path_in]
        call    copy_arg
.skipsp2:
        mov     al, [rsi]
        test    al, al
        jz      .usage
        cmp     al, ' '
        je      .sp2
        cmp     al, 9
        je      .sp2
        jmp     .arg2
.sp2:
        inc     rsi
        jmp     .skipsp2
.arg2:
        lea     rdi, [path_out]
        call    copy_arg
        add     rsp, 40
        ret
.usage:
        lea     rsi, [err_usage]
        jmp     fail

copy_arg:
        mov     al, [rsi]
        cmp     al, '"'
        jne     .plain
        inc     rsi
.ql:
        mov     al, [rsi]
        test    al, al
        jz      .end
        cmp     al, '"'
        je      .qend
        mov     [rdi], al
        inc     rdi
        inc     rsi
        jmp     .ql
.qend:
        inc     rsi
        jmp     .end
.plain:
        mov     al, [rsi]
        test    al, al
        jz      .end
        cmp     al, ' '
        je      .end
        cmp     al, 9
        je      .end
        mov     [rdi], al
        inc     rdi
        inc     rsi
        jmp     .plain
.end:
        mov     byte [rdi], 0
        ret

; ------------------------------------------------------------
read_source:
        sub     rsp, 72
        lea     rcx, [path_in]
        mov     edx, GENERIC_READ
        mov     r8d, 1
        xor     r9d, r9d
        mov     qword [rsp + 32], OPEN_EXISTING
        mov     qword [rsp + 40], FILE_ATTRIBUTE_NORMAL
        mov     qword [rsp + 48], 0
        call    [CreateFileA]
        cmp     rax, -1
        je      .fail
        mov     [file_handle], rax
        mov     rcx, rax
        lea     rdx, [in_buf]
        mov     r8d, 1048575
        lea     r9, [bytes_io]
        mov     qword [rsp + 32], 0
        call    [ReadFile]
        mov     rax, [bytes_io]
        mov     [in_len], rax
        lea     rdi, [in_buf]
        mov     byte [rdi + rax], 0
        lea     rax, [in_buf]
        cmp     byte [rax], 0xEF
        jne     .nobom
        cmp     byte [rax + 1], 0xBB
        jne     .nobom
        cmp     byte [rax + 2], 0xBF
        jne     .nobom
        add     rax, 3
.nobom:
        mov     [src_ptr], rax
        mov     rcx, [file_handle]
        call    [CloseHandle]
        add     rsp, 72
        ret
.fail:
        lea     rsi, [err_read]
        jmp     fail

; ------------------------------------------------------------
write_output:
        sub     rsp, 72
        lea     rcx, [path_out]
        mov     edx, GENERIC_WRITE
        xor     r8d, r8d
        xor     r9d, r9d
        mov     qword [rsp + 32], CREATE_ALWAYS
        mov     qword [rsp + 40], FILE_ATTRIBUTE_NORMAL
        mov     qword [rsp + 48], 0
        call    [CreateFileA]
        cmp     rax, -1
        je      .fail
        mov     [file_handle], rax
        mov     rcx, rax
        mov     rdx, [out_base]
        mov     r8, [out_len]
        lea     r9, [bytes_io]
        mov     qword [rsp + 32], 0
        call    [WriteFile]
        mov     rcx, [file_handle]
        call    [CloseHandle]
        add     rsp, 72
        ret
.fail:
        lea     rsi, [err_write]
        jmp     fail

; ------------------------------------------------------------
;  emit_char: al -> [out_base + out_len]; clobbers rdx, r8
; ------------------------------------------------------------
emit_char:
        mov     rdx, [out_len]
        mov     r8, [out_base]
        mov     [r8 + rdx], al
        inc     rdx
        mov     [out_len], rdx
        ret

;  emit_str: rsi = zero-terminated
emit_str:
        sub     rsp, 40
.loop:
        mov     al, [rsi]
        test    al, al
        jz      .done
        call    emit_char
        inc     rsi
        jmp     .loop
.done:
        add     rsp, 40
        ret

;  emit_code: rsi = line, + CRLF
emit_code:
        sub     rsp, 40
        call    emit_str
        call    emit_nl
        add     rsp, 40
        ret

emit_nl:
        sub     rsp, 40
        mov     al, 13
        call    emit_char
        mov     al, 10
        call    emit_char
        add     rsp, 40
        ret

;  emit_int: rax = unsigned -> decimal
emit_int:
        sub     rsp, 40
        lea     rdi, [int_buf + 31]
        mov     byte [rdi], 0
        mov     rbx, 10
.loop:
        xor     edx, edx
        div     rbx
        add     dl, '0'
        dec     rdi
        mov     [rdi], dl
        test    rax, rax
        jnz     .loop
        mov     rsi, rdi
        call    emit_str
        add     rsp, 40
        ret

;  emit_bytes: rsi = src, rcx = len (binary safe)
emit_bytes:
        sub     rsp, 40
.loop:
        test    rcx, rcx
        jz      .done
        mov     al, [rsi]
        call    emit_char
        inc     rsi
        dec     rcx
        jmp     .loop
.done:
        add     rsp, 40
        ret

; ------------------------------------------------------------
;  emit_label / emit_jz / emit_jmp: rax = id
; ------------------------------------------------------------
emit_label:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_dotl]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        mov     al, ':'
        call    emit_char
        call    emit_nl
        add     rsp, 40
        ret

emit_jz:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_jz]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        add     rsp, 40
        ret

emit_jmp:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_jmp]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        add     rsp, 40
        ret

;  emit_mov_rax_imm: rax = value
emit_mov_rax_imm:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_mov_rax_imm]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        add     rsp, 40
        ret

;  emit_varref: rax = id -> "[var_<id>]"
emit_varref:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_var_open]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        mov     al, ']'
        call    emit_char
        add     rsp, 40
        ret

;  emit_load_var: rax = id -> "        mov rax, [var_<id>]"
emit_load_var:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_load_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_varref
        call    emit_nl
        add     rsp, 40
        ret

;  emit_store_var: rax = id -> "        mov [var_<id>], rax"
emit_store_var:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_store_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_varref
        lea     rsi, [str_store_post]
        call    emit_str
        call    emit_nl
        add     rsp, 40
        ret

; ------------------------------------------------------------
;  emit_slot_load_rax: rax = slot -> "mov rax, [rbp - 8*(slot+1)]"
; ------------------------------------------------------------
emit_slot_load_rax:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_rbp_load_rax_pre]
        call    emit_str
        mov     rax, [tmp_val]
        inc     rax
        shl     rax, 3
        call    emit_int
        lea     rsi, [str_close_nl]
        call    emit_str
        add     rsp, 40
        ret

;  emit_slot_load_rbx: rax = slot -> "mov rbx, [rbp - 8*(slot+1)]"
emit_slot_load_rbx:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_rbp_load_rbx_pre]
        call    emit_str
        mov     rax, [tmp_val]
        inc     rax
        shl     rax, 3
        call    emit_int
        lea     rsi, [str_close_nl]
        call    emit_str
        add     rsp, 40
        ret

;  emit_slot_store: rax = slot, rdx = postfix string ("], rax" / "], rbx")
emit_slot_store:
        sub     rsp, 40
        mov     [tmp_val], rax
        mov     [tmp_ptr], rdx
        lea     rsi, [str_rbp_store_pre]
        call    emit_str
        mov     rax, [tmp_val]
        inc     rax
        shl     rax, 3
        call    emit_int
        mov     rsi, [tmp_ptr]
        call    emit_str
        call    emit_nl
        add     rsp, 40
        ret

;  emit_field_rax: rax = offset -> "mov rax, [rax + off]"
emit_field_rax:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_field_rax_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        lea     rsi, [str_close_nl]
        call    emit_str
        add     rsp, 40
        ret

;  emit_field_rbx: rax = offset -> "mov [rbx + off], rax"
emit_field_rbx:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_field_rbx_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        lea     rsi, [str_field_rbx_post]
        call    emit_str
        call    emit_nl
        add     rsp, 40
        ret

;  emit_call_f / emit_call_m: rax = idx
emit_call_f:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_call_f_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        add     rsp, 40
        ret

emit_call_m:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_call_m_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        add     rsp, 40
        ret

;  emit_lea_obj_rax / emit_lea_obj_rbx / emit_lea_str_rax: rax = id
emit_lea_obj_rax:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_lea_obj_rax_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        lea     rsi, [str_close_nl]
        call    emit_str
        add     rsp, 40
        ret

emit_lea_obj_rbx:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_lea_obj_rbx_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        lea     rsi, [str_close_nl]
        call    emit_str
        add     rsp, 40
        ret

emit_lea_str_rax:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_lea_str_rax_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        lea     rsi, [str_close_nl]
        call    emit_str
        add     rsp, 40
        ret

;  emit_fn_label / emit_m_label: rax = id -> "f_N:" / "m_N:"
emit_fn_label:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_fn_label_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        lea     rsi, [str_colon_nl]
        call    emit_str
        add     rsp, 40
        ret

emit_m_label:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_m_label_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        lea     rsi, [str_colon_nl]
        call    emit_str
        add     rsp, 40
        ret

;  emit_sub_rsp: rax = N
emit_sub_rsp:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_sub_rsp_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        add     rsp, 40
        ret

;  emit_store_arg: rax = slot, rdx = pointer to reg name string
emit_store_arg:
        sub     rsp, 40
        mov     [tmp_val], rax
        mov     [tmp_ptr], rdx
        lea     rsi, [str_mov_arg_pre]
        call    emit_str
        mov     rax, [tmp_val]
        inc     rax
        shl     rax, 3
        call    emit_int
        lea     rsi, [str_arg_sep]
        call    emit_str
        mov     rsi, [tmp_ptr]
        call    emit_str
        call    emit_nl
        add     rsp, 40
        ret

; ------------------------------------------------------------
;  emit_add_rsp: rax = N -> "        add rsp, N"
; ------------------------------------------------------------
emit_add_rsp:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_add_rsp_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        add     rsp, 40
        ret

;  emit_mov_reg_imm: rdx = regname ptr, rax = value
emit_mov_reg_imm:
        sub     rsp, 40
        mov     [tmp_ptr], rdx
        mov     [tmp_val], rax
        lea     rsi, [str_mov_pre]
        call    emit_str
        mov     rsi, [tmp_ptr]
        call    emit_str
        lea     rsi, [str_comma_sp]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        add     rsp, 40
        ret

;  emit_load_vtable_self: rax = arity (число явных аргументов)
;  "mov r11, [rsp + 8*arity]" + "mov r11, [r11]"
emit_load_vtable_self:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_mov_r11_rsp_pre]
        call    emit_str
        mov     rax, [tmp_val]
        shl     rax, 3
        call    emit_int
        lea     rsi, [str_close_nl]
        call    emit_str
        lea     rsi, [str_mov_r11_r11]
        call    emit_code
        add     rsp, 40
        ret

;  emit_call_vtable: rax = midx -> "call qword [r11 + 8*midx]"
emit_call_vtable:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_call_vt_pre]
        call    emit_str
        mov     rax, [tmp_val]
        shl     rax, 3
        call    emit_int
        lea     rsi, [str_close_nl]
        call    emit_str
        add     rsp, 40
        ret

;  emit_ctor_alloc: rax = size -> "mov edi, size" + "call rt_alloc"
emit_ctor_alloc:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_mov_edi_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        lea     rsi, [str_call_rt_alloc]
        call    emit_code
        add     rsp, 40
        ret

;  emit_vt_init: rax = ti -> "lea rcx, [vt_N]" + "mov [rbx], rcx"
emit_vt_init:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_lea_vt_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        lea     rsi, [str_close_nl]
        call    emit_str
        lea     rsi, [str_mov_rbx_rcx]
        call    emit_code
        add     rsp, 40
        ret

;  emit_load_vtable_rdi: "mov r11, [rdi]"
emit_load_vtable_rdi:
        sub     rsp, 40
        lea     rsi, [str_mov_r11_rdi]
        call    emit_code
        add     rsp, 40
        ret

;  emit_jump_pre: rdx = prefix ptr ("        jl .L"), rax = id
emit_jump_pre:
        sub     rsp, 40
        mov     [tmp_val], rax
        mov     [tmp_ptr], rdx
        mov     rsi, [tmp_ptr]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        call    emit_nl
        add     rsp, 40
        ret

;  emit_inc_rax: "inc rax"
emit_inc_rax:
        sub     rsp, 40
        lea     rsi, [str_inc_rax]
        call    emit_code
        add     rsp, 40
        ret

; ------------------------------------------------------------
;  emit_prelude / emit_postlude
; ------------------------------------------------------------
emit_prelude:
        sub     rsp, 40
        lea     rsi, [tpl_pre]
        call    emit_str
        add     rsp, 40
        ret

emit_postlude:
        sub     rsp, 40
        lea     rsi, [tpl_exit]
        call    emit_str
        mov     rsi, fn_buf
        mov     rcx, [fn_len]
        call    emit_bytes
        lea     rsi, [tpl_runtime]
        call    emit_str
        call    emit_strings
        call    emit_vtables
        lea     rsi, [tpl_post_bss]
        call    emit_str
        call    emit_vars
        lea     rsi, [tpl_import]
        call    emit_str
        add     rsp, 40
        ret

;  emit_vtables: таблицы виртуальных методов классов
emit_vtables:
        sub     rsp, 40
        mov     qword [tmp_idx], 0
.tloop:
        mov     rax, [tmp_idx]
        cmp     rax, [ty_count]
        jae     .done
        cmp     qword [ty_isclass + rax*8], 0
        je      .next
        lea     rsi, [str_vt_decl]
        call    emit_str
        mov     rax, [tmp_idx]
        call    emit_int
        lea     rsi, [str_dq_pre]
        call    emit_str
        mov     rax, [tmp_idx]
        mov     rcx, [ty_nmethods + rax*8]
        test    rcx, rcx
        jnz     .mloop_init
        lea     rsi, [str_zero]
        call    emit_str
        jmp     .nl
.mloop_init:
        mov     qword [tmp_j], 0
.mloop:
        mov     rax, [tmp_j]
        mov     rdx, [tmp_idx]
        shl     rdx, 5
        add     rdx, rax
        mov     rax, [ty_mlabels + rdx*8]
        mov     [tmp_val], rax
        lea     rsi, [str_m_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        inc     qword [tmp_j]
        mov     rax, [tmp_idx]
        mov     rcx, [tmp_j]
        cmp     rcx, [ty_nmethods + rax*8]
        jae     .nl
        lea     rsi, [str_comma]
        call    emit_str
        jmp     .mloop
.nl:
        call    emit_nl
.next:
        inc     qword [tmp_idx]
        jmp     .tloop
.done:
        add     rsp, 40
        ret

;  emit_vars: глобальные переменные
emit_vars:
        sub     rsp, 40
        mov     qword [tmp_idx], 0
.gloop:
        mov     rax, [tmp_idx]
        cmp     rax, [g_count]
        jae     .done
        lea     rsi, [str_var_decl]
        call    emit_str
        mov     rax, [tmp_idx]
        call    emit_int
        lea     rsi, [str_dq0]
        call    emit_str
        call    emit_nl
        inc     qword [tmp_idx]
        jmp     .gloop
.done:
        add     rsp, 40
        ret

;  emit_strings: "  str_N db b1,b2,...,0"
emit_strings:
        sub     rsp, 40
        mov     qword [tmp_idx], 0
.sloop:
        mov     rax, [tmp_idx]
        cmp     rax, [str_count]
        jae     .done
        lea     rsi, [str_str_decl]
        call    emit_str
        mov     rax, [tmp_idx]
        call    emit_int
        lea     rsi, [str_db_pre]
        call    emit_str
        mov     qword [tmp_j], 0
.bloop:
        mov     rax, [tmp_j]
        mov     rcx, [tmp_idx]
        lea     rdx, [str_lens]
        cmp     rax, [rdx + rcx*8]
        jae     .endbytes
        lea     rdx, [str_offs]
        mov     rdx, [rdx + rcx*8]
        add     rdx, rax
        lea     rsi, [str_pool]
        movzx   rax, byte [rsi + rdx]
        call    emit_int
        lea     rsi, [str_comma]
        call    emit_str
        inc     qword [tmp_j]
        jmp     .bloop
.endbytes:
        lea     rsi, [str_zero]
        call    emit_str
        call    emit_nl
        inc     qword [tmp_idx]
        jmp     .sloop
.done:
        add     rsp, 40
        ret

; ------------------------------------------------------------
;  fail_line: rsi = message + " at line N"
; ------------------------------------------------------------
fail_line:
        and     rsp, -16
        sub     rsp, 48
        lea     rdi, [err_buf]
.copy:
        mov     al, [rsi]
        test    al, al
        jz      .copied
        mov     [rdi], al
        inc     rdi
        inc     rsi
        jmp     .copy
.copied:
        lea     rsi, [str_at_line]
.msg:
        mov     al, [rsi]
        test    al, al
        jz      .num
        mov     [rdi], al
        inc     rdi
        inc     rsi
        jmp     .msg
.num:
        mov     rax, [line_no]
        cmp     qword [tok_kind], 0
        jne     .use_line
        cmp     rax, 1
        jbe     .use_line
        dec     rax
.use_line:
        lea     rsi, [err_numbuf + 31]
        mov     byte [rsi], 0
        mov     rbx, 10
.nd:
        xor     edx, edx
        div     rbx
        add     dl, '0'
        dec     rsi
        mov     [rsi], dl
        test    rax, rax
        jnz     .nd
.ncopy:
        mov     al, [rsi]
        test    al, al
        jz      .end
        mov     [rdi], al
        inc     rdi
        inc     rsi
        jmp     .ncopy
.end:
        mov     byte [rdi], 13
        mov     byte [rdi + 1], 10
        add     rdi, 2
        mov     ecx, -12
        call    [GetStdHandle]
        mov     rcx, rax
        lea     rdx, [err_buf]
        mov     r8, rdi
        sub     r8, rdx
        lea     r9, [bytes_io]
        mov     qword [rsp + 32], 0
        call    [WriteFile]
        mov     ecx, 1
        call    [ExitProcess]

;  fail: rsi = message
fail:
        and     rsp, -16
        sub     rsp, 48
        mov     [tmp_msg], rsi
        mov     ecx, -12
        call    [GetStdHandle]
        mov     rcx, rax
        mov     rdx, [tmp_msg]
        xor     r8, r8
.len:
        mov     al, [rdx + r8]
        test    al, al
        jz      .go
        inc     r8
        jmp     .len
.go:
        lea     r9, [bytes_io]
        mov     qword [rsp + 32], 0
        call    [WriteFile]
        mov     ecx, 1
        call    [ExitProcess]

include 'lexer.inc'
include 'tables.inc'
include 'expr.inc'
include 'stmt.inc'

; ============================================================
;  data
; ============================================================
section '.data' data readable writeable

str_dotl        db '.L',0
str_jz          db '        jz .L',0
str_jmp         db '        jmp .L',0
str_mov_rax_imm db '        mov rax, ',0
str_var_open    db '[var_',0
str_load_pre    db '        mov rax, ',0
str_store_pre   db '        mov ',0
str_store_post  db ', rax',0
str_var_decl    db '  var_',0
str_obj_decl    db '  obj_',0
str_str_decl    db '  str_',0
str_dq0         db ' dq 0',0
str_rb_pre      db ' rb ',0
str_db_pre      db ' db ',0
str_comma       db ',',0
str_zero        db '0',0
str_vt_decl     db '  vt_',0
str_dq_pre      db ' dq ',0
str_m_pre       db 'm_',0
str_add_rsp_pre db '        add rsp, ',0
str_mov_pre     db '        mov ',0
str_comma_sp    db ', ',0
str_mov_r11_rsp_pre db '        mov r11, [rsp + ',0
str_mov_r11_r11 db '        mov r11, [r11]',0
str_call_vt_pre db '        call qword [r11 + ',0
str_mov_edi_pre db '        mov edi, ',0
str_call_rt_alloc db '        call rt_alloc',0
str_lea_vt_pre  db '        lea rcx, [vt_',0
str_mov_rbx_rcx db '        mov [rbx], rcx',0
str_mov_rax_rbx_s db '        mov rax, rbx',0
str_mov_rdi_rax_s db '        mov rdi, rax',0
str_mov_rsi_rax_s db '        mov rsi, rax',0
str_mov_rdx_rax_s db '        mov rdx, rax',0
str_mov_rdi_rbx_s db '        mov rdi, rbx',0
str_mov_rsi_rbx_s db '        mov rsi, rbx',0
str_mov_rdi_rcx_s db '        mov rdi, rcx',0
str_mov_rsi_rbx2_s db '        mov rsi, rbx',0
str_mov_rsi_rdx_s db '        mov rsi, rdx',0
str_load_len_rax db '        mov rax, [rax]',0
str_call_print_float db '        call print_float',0
str_call_print_arr db '        call rt_print_arr',0
str_call_print_int db '        call print_int',0

str_rbp_load_rax_pre  db '        mov rax, [rbp - ',0
str_rbp_load_rbx_pre  db '        mov rbx, [rbp - ',0
str_rbp_store_pre     db '        mov [rbp - ',0
str_close_nl          db ']',13,10,0
str_field_rax_pre     db '        mov rax, [rax + ',0
str_field_rbx_pre     db '        mov [rbx + ',0
str_field_rbx_post    db '], rax',0
str_call_f_pre        db '        call f_',0
str_call_m_pre        db '        call m_',0
str_lea_obj_rax_pre   db '        lea rax, [obj_',0
str_lea_obj_rbx_pre   db '        lea rbx, [obj_',0
str_lea_str_rax_pre   db '        lea rax, [str_',0
str_fn_label_pre      db 'f_',0
str_m_label_pre       db 'm_',0
str_colon_nl          db ':',13,10,0
str_sub_rsp_pre       db '        sub rsp, ',0
str_mov_arg_pre       db '        mov [rbp - ',0
str_arg_sep           db '], ',0

reg_rdi         db 'rdi',0
reg_rsi         db 'rsi',0
reg_rdx         db 'rdx',0
reg_rcx         db 'rcx',0
reg_r8          db 'r8',0
reg_r9          db 'r9',0
arg_regs        dq reg_rdi, reg_rsi, reg_rdx, reg_rcx, reg_r8, reg_r9

prim_int        db 'int',0
prim_bool       db 'bool',0
prim_str        db 'str',0
prim_void       db 'void',0
prim_float      db 'float',0
str_mov_r11_rdi db '        mov r11, [rdi]',0
str_inc_rax     db '        inc rax',0
str_jl_pre      db '        jl .L',0
str_jge_pre     db '        jge .L',0
str_jne_pre     db '        jne .L',0
str_je_pre      db '        je .L',0
str_mov_rax_rbx db '        mov rax, rbx',0

err_usage  db 'zhar: usage: zhar.exe input.zhar output.asm',13,10,0
err_read   db 'zhar: cannot read input file',13,10,0
err_write  db 'zhar: cannot write output file',13,10,0
err_char   db 'zhar: unknown character in source',0
err_vars   db 'zhar: table limit exceeded (variables/types/functions)',13,10,0
err_strpool db 'zhar: string pool overflow',13,10,0
err_syntax db 'zhar: syntax error',0
err_type   db 'zhar: type error',0
err_undef  db 'zhar: undefined name',0
err_redef  db 'zhar: already defined',0
err_limit  db 'zhar: too many locals or fields in a function/type',0
err_unterm db 'zhar: unterminated string literal',0
str_at_line db ' at line ',0

; ============================================================
;  bss
; ============================================================
section '.bss' data readable writeable

in_buf      rb 1048576
out_buf     rb 16777216
fn_buf      rb 4194304
str_pool    rb 1048576
int_buf     rb 64
path_in     rb 512
path_out    rb 512
err_buf     rb 256
err_numbuf  rb 32

out_len     rq 1
in_len      rq 1
src_ptr     rq 1
line_no     rq 1
file_handle rq 1
bytes_io    rq 1
out_base    rq 1
saved_base  rq 1
saved_len   rq 1
str_pool_len rq 1

tok_kind    rq 1
tok_sym     rq 1
tok_num     rq 1
tok_nlen    rq 1
tok_name    rb 64
tok_str_off rq 1
tok_str_len rq 1

pk_valid    rq 1
pk_kind     rq 1
pk_sym      rq 1
pk_num      rq 1
pk_nlen     rq 1
pk_name     rb 64
pk_str_off  rq 1
pk_str_len  rq 1

; --- strings table
str_offs    rq 16384
str_lens    rq 16384
str_count   rq 1

; --- globals (1024)
g_names     rb 32768
g_types     rq 1024
g_count     rq 1

; --- functions (1024, 16 параметров)
fn_names    rb 32768
fn_arity    rq 1024
fn_ret      rq 1024
fn_count    rq 1

; --- types (128, по 32 поля и 32 метода)
ty_names    rb 4096
ty_nfields  rq 128
ty_nmethods rq 128
ty_base     rq 128
ty_isclass  rq 128
ty_size     rq 128
ty_fnames   rb 131072
ty_ftypes   rq 4096
ty_foffs    rq 4096
ty_mnames   rb 131072
ty_mlabels  rq 4096
ty_marity   rq 4096
ty_mret     rq 4096
ty_mown     rq 4096
ty_count    rq 1
m_count     rq 1

; --- array types (256)
arr_elem    rq 256
arr_count   rq 1

; --- objects (не используются, оставлено для совместимости)
obj_count   rq 1
obj_sizes   rq 256

; --- locals
loc_names   rb 8192
loc_types   rq 256
loc_slots   rq 256
loc_count   rq 1

; --- function context
cur_fn      rq 1
cur_is_method rq 1
cur_type    rq 1
frame_slots rq 1

; --- codegen temp
tmp_val     rq 1
tmp_id      rq 1
tmp_store_id rq 1
tmp_cmp     rq 1
tmp_add     rq 1
tmp_mul     rq 1
tmp_idx     rq 1
tmp_j       rq 1
tmp_msg     rq 1
tmp_name    rq 1
tmp_len     rq 1
tmp_ptr     rq 1
tmp_kind    rq 1
tmp_type    rq 1
tmp_tid     rq 1
tmp_fidx    rq 1
tmp_midx    rq 1
tmp_off     rq 1
tmp_label   rq 1
tmp_nargs   rq 1
tmp_i       rq 1
tmp_slot    rq 1
tmp_mask    rq 1
tmp_f_base  rq 1
tmp_f_stride rq 1
tmp_f_count rq 1
tmp_f_name  rq 1
tmp_f_len   rq 1
stmt_name   rb 64
stmt_nlen   rq 1
tok2_name   rb 64
tok2_nlen   rq 1

label_id    rq 1
lbl_sp      rq 1
lbl_stack   rq 256

; --- v1.0 additions
fn_len      rq 1
eval_depth  rq 1
cur_ret_type rq 1
cur_ret_lbl rq 1
param_n     rq 1
param_names rb 1024
param_types rq 16
param_lens  rq 16
fn_args     rq 16384
m_args      rq 65536
mem_name    rb 64
mem_nlen    rq 1
fname_buf   rb 64
fname_len   rq 1
tname_buf   rb 64
tname_len   rq 1
ret_val_tmp rq 1
argc_tmp    rq 1
super_flag  rq 1
brk_stack   rq 64
cont_stack  rq 64
loop_sp     rq 1
m_arity_tmp rq 1
for_name    rb 64
for_var     rb 64
for_varlen  rq 1
for_is_global rq 1
m_label_tmp rq 1
empty_arr_flag rq 1

; ============================================================
;  imports
; ============================================================
section '.idata' import data readable writeable
  dd 0,0,0,RVA kernel_name,RVA kernel_table
  dd 0,0,0,0,0

  kernel_table:
    GetCommandLineA dq RVA _GetCommandLineA
    CreateFileA     dq RVA _CreateFileA
    ReadFile        dq RVA _ReadFile
    WriteFile       dq RVA _WriteFile
    CloseHandle     dq RVA _CloseHandle
    GetStdHandle    dq RVA _GetStdHandle
    ExitProcess     dq RVA _ExitProcess
    GetProcessHeap  dq RVA _GetProcessHeap
    HeapAlloc       dq RVA _HeapAlloc
    dq 0

  kernel_name db 'KERNEL32.DLL',0

  _GetCommandLineA dw 0
    db 'GetCommandLineA',0
  _CreateFileA dw 0
    db 'CreateFileA',0
  _ReadFile dw 0
    db 'ReadFile',0
  _WriteFile dw 0
    db 'WriteFile',0
  _CloseHandle dw 0
    db 'CloseHandle',0
  _GetStdHandle dw 0
    db 'GetStdHandle',0
  _ExitProcess dw 0
    db 'ExitProcess',0
  _GetProcessHeap dw 0
    db 'GetProcessHeap',0
  _HeapAlloc dw 0
    db 'HeapAlloc',0

include 'templates.inc'
