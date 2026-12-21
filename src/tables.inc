; ============================================================
;  tables.inc - таблицы имён, типов, функций + emit-хелперы
; ============================================================

section '.data' data readable writeable

str_pop_pre        db '        pop ',0
str_pop_rbx_s      db '        pop rbx',0
str_sub8           db '        sub rsp, 8',0
str_add8           db '        add rsp, 8',0
str_sub32          db '        sub rsp, 32',0
str_sub40          db '        sub rsp, 40',0
str_push_rbp       db '        push rbp',0
str_mov_rbp_rsp    db '        mov rbp, rsp',0
str_sub_rsp512     db '        sub rsp, 2048',0
str_xor_eax        db '        xor eax, eax',0
str_mov_rsp_rbp    db '        mov rsp, rbp',0
str_pop_rbp        db '        pop rbp',0
str_ret_s          db '        ret',0
str_store_rax      db '], rax',0
str_frbx_rcx_pre   db '        mov [rbx + ',0
str_frbx_rcx_post  db '], rcx',0
str_mov_rbx_rax_s  db '        mov rbx, rax',0
str_mov_rax_0      db '        xor eax, eax',0
str_self           db 'self',0
str_mov_rax_rbp_plus_pre db '        mov rax, [rbp + ',0

section '.text' code readable executable

; ------------------------------------------------------------
;  name_match: rdi=stored(zero-terminated), rsi=name, rcx=len -> rax 1/0
; ------------------------------------------------------------
name_match:
        xor     r8, r8
.cmp:
        cmp     r8, rcx
        jae     .end
        mov     al, [rdi + r8]
        cmp     al, [rsi + r8]
        jne     .no
        inc     r8
        jmp     .cmp
.end:
        cmp     byte [rdi + r8], 0
        jne     .no
        mov     rax, 1
        ret
.no:
        xor     rax, rax
        ret

; ------------------------------------------------------------
;  name_store: rdi=dst, rsi=src, rcx=len -> rax = записанная длина
; ------------------------------------------------------------
name_store:
        cmp     rcx, 31
        jbe     .ok
        mov     rcx, 31
.ok:
        xor     r8, r8
.loop:
        cmp     r8, rcx
        jae     .end
        mov     al, [rsi + r8]
        mov     [rdi + r8], al
        inc     r8
        jmp     .loop
.end:
        mov     byte [rdi + r8], 0
        mov     rax, rcx
        ret

; ------------------------------------------------------------
;  find_in_table: rdi=base, rax=count, rdx=stride, rsi=name, rcx=len
;  -> rax = index or -1
; ------------------------------------------------------------
find_in_table:
        push    r12
        push    r13
        push    r14
        push    r15
        push    rbx
        push    r10
        mov     r12, rdi
        mov     r13, rax
        mov     r14, rdx
        mov     r15, rsi
        mov     rbx, rcx
        xor     r10, r10
.loop:
        cmp     r10, r13
        jae     .notfound
        mov     rdi, r12
        mov     rsi, r15
        mov     rcx, rbx
        call    name_match
        test    rax, rax
        jnz     .found
        add     r12, r14
        inc     r10
        jmp     .loop
.found:
        mov     rax, r10
        jmp     .out
.notfound:
        mov     rax, -1
.out:
        pop     r10
        pop     rbx
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret

; ------------------------------------------------------------
;  copy_tok_to: rdi=dst -> rax = длина
; ------------------------------------------------------------
copy_tok_to:
        push    rdi
        mov     rsi, tok_name
        mov     rcx, [tok_nlen]
        call    name_store
        pop     rdi
        ret

; ------------------------------------------------------------
;  type_find: rsi=name, rcx=len -> rax = код типа or -1
; ------------------------------------------------------------
type_find:
        push    r12
        push    r13
        mov     r12, rsi
        mov     r13, rcx
        lea     rdi, [prim_int]
        mov     rsi, r12
        mov     rcx, r13
        call    name_match
        test    rax, rax
        jnz     .int
        lea     rdi, [prim_bool]
        mov     rsi, r12
        mov     rcx, r13
        call    name_match
        test    rax, rax
        jnz     .bool
        lea     rdi, [prim_str]
        mov     rsi, r12
        mov     rcx, r13
        call    name_match
        test    rax, rax
        jnz     .str
        lea     rdi, [prim_void]
        mov     rsi, r12
        mov     rcx, r13
        call    name_match
        test    rax, rax
        jnz     .void
        lea     rdi, [prim_float]
        mov     rsi, r12
        mov     rcx, r13
        call    name_match
        test    rax, rax
        jnz     .float
        lea     rdi, [ty_names]
        mov     rax, [ty_count]
        mov     edx, 32
        mov     rsi, r12
        mov     rcx, r13
        call    find_in_table
        cmp     rax, -1
        je      .out
        add     rax, TY_USER
        jmp     .out
.int:
        xor     eax, eax
        jmp     .out
.bool:
        mov     eax, TY_BOOL
        jmp     .out
.str:
        mov     eax, TY_STR
        jmp     .out
.void:
        mov     eax, TY_VOID
        jmp     .out
.float:
        mov     eax, TY_FLOAT
.out:
        pop     r13
        pop     r12
        ret

; ------------------------------------------------------------
;  type_add: rsi=name, rcx=len -> rax = код типа (TY_USER + ti)
; ------------------------------------------------------------
type_add:
        push    r12
        push    r13
        mov     r12, rsi
        mov     r13, rcx
        mov     rax, [ty_count]
        cmp     rax, 128
        jae     .limit
        mov     rdi, rax
        shl     rdi, 5
        lea     rdx, [ty_names]
        add     rdi, rdx
        mov     rsi, r12
        mov     rcx, r13
        call    name_store
        mov     rax, [ty_count]
        mov     qword [ty_nfields + rax*8], 0
        mov     qword [ty_nmethods + rax*8], 0
        mov     qword [ty_base + rax*8], -1
        mov     qword [ty_isclass + rax*8], 0
        mov     qword [ty_size + rax*8], 0
        inc     qword [ty_count]
        add     rax, TY_USER
        pop     r13
        pop     r12
        ret
.limit:
        lea     rsi, [err_limit]
        jmp     fail_line

; ------------------------------------------------------------
;  array_type_get: rdi = тип элемента -> rax = TY_ARR + ai
; ------------------------------------------------------------
array_type_get:
        push    r12
        push    r13
        mov     r12, rdi
        xor     r13, r13
.loop:
        cmp     r13, [arr_count]
        jae     .add
        lea     rax, [arr_elem]
        cmp     [rax + r13*8], r12
        je      .found
        inc     r13
        jmp     .loop
.found:
        lea     rax, [TY_ARR]
        add     rax, r13
        pop     r13
        pop     r12
        ret
.add:
        mov     rax, [arr_count]
        cmp     rax, 256
        jae     .limit
        lea     rcx, [arr_elem]
        mov     [rcx + rax*8], r12
        inc     qword [arr_count]
        lea     rax, [TY_ARR]
        add     rax, r13
        pop     r13
        pop     r12
        ret
.limit:
        lea     rsi, [err_limit]
        jmp     fail_line

;  array_elem: rax = тип -> rax = тип элемента или -1
array_elem:
        cmp     rax, TY_ARR
        jb      .none
        sub     rax, TY_ARR
        cmp     rax, [arr_count]
        jae     .none
        lea     rcx, [arr_elem]
        mov     rax, [rcx + rax*8]
        ret
.none:
        mov     rax, -1
        ret

;  arr_kind_code: rax = тип массива -> rax = код вида для печати
;  0=int 1=str 2=float, >=4 = вложенный массив (4+код элемента)
arr_kind_code:
        push    r12
        mov     r12, rax
        call    array_elem
        cmp     rax, TY_STR
        jne     .k1
        mov     rax, 1
        pop     r12
        ret
.k1:
        cmp     rax, TY_FLOAT
        jne     .k2
        mov     rax, 2
        pop     r12
        ret
.k2:
        cmp     rax, TY_ARR
        jb      .k0
        call    arr_kind_code
        add     rax, 4
        pop     r12
        ret
.k0:
        xor     eax, eax
        pop     r12
        ret

;  common_class_type: rax=a, rcx=b -> rax=общий предок классов или -1
common_class_type:
        push    r12
        push    r13
        mov     r12, rax
        mov     r13, rcx
        cmp     r12, TY_USER
        jb      .none
        cmp     r12, TY_ARR
        jae     .none
        cmp     r13, TY_USER
        jb      .none
        cmp     r13, TY_ARR
        jae     .none
        sub     r12, TY_USER
        sub     r13, TY_USER
        cmp     qword [ty_isclass + r12*8], 0
        je      .none
        cmp     qword [ty_isclass + r13*8], 0
        je      .none
.walka:
        mov     r8, r13
.walkb:
        cmp     r8, r12
        je      .found
        mov     r8, [ty_base + r8*8]
        cmp     r8, -1
        je      .nexta
        cmp     r8, 128
        jae     .nexta
        jmp     .walkb
.nexta:
        mov     r12, [ty_base + r12*8]
        cmp     r12, -1
        je      .none
        cmp     r12, 128
        jae     .none
        jmp     .walka
.found:
        lea     rax, [r12 + TY_USER]
        pop     r13
        pop     r12
        ret
.none:
        mov     rax, -1
        pop     r13
        pop     r12
        ret

; ------------------------------------------------------------
;  globals (1024)
; ------------------------------------------------------------
global_find:
        lea     rdi, [g_names]
        mov     rax, [g_count]
        mov     edx, 32
        jmp     find_in_table

global_add:
        push    r12
        push    r13
        push    r14
        mov     r12, rsi
        mov     r13, rcx
        mov     r14, rdx
        mov     rax, [g_count]
        cmp     rax, 1024
        jae     .limit
        mov     rdi, rax
        shl     rdi, 5
        lea     rdx, [g_names]
        add     rdi, rdx
        mov     rsi, r12
        mov     rcx, r13
        call    name_store
        mov     rax, [g_count]
        mov     [g_types + rax*8], r14
        inc     qword [g_count]
        pop     r14
        pop     r13
        pop     r12
        ret
.limit:
        lea     rsi, [err_vars]
        jmp     fail

; ------------------------------------------------------------
;  locals (64)
; ------------------------------------------------------------
local_find:
        lea     rdi, [loc_names]
        mov     rax, [loc_count]
        mov     edx, 32
        jmp     find_in_table

local_add:
        push    r12
        push    r13
        push    r14
        mov     r12, rsi
        mov     r13, rcx
        mov     r14, rdx
        mov     rax, [loc_count]
        cmp     rax, 256
        jae     .limit
        mov     rdi, rax
        shl     rdi, 5
        lea     rdx, [loc_names]
        add     rdi, rdx
        mov     rsi, r12
        mov     rcx, r13
        call    name_store
        mov     rax, [loc_count]
        mov     [loc_types + rax*8], r14
        mov     rcx, [frame_slots]
        mov     [loc_slots + rax*8], rcx
        inc     qword [frame_slots]
        inc     qword [loc_count]
        pop     r14
        pop     r13
        pop     r12
        ret
.limit:
        lea     rsi, [err_limit]
        jmp     fail_line

; ------------------------------------------------------------
;  functions (1024)
; ------------------------------------------------------------
fn_find:
        lea     rdi, [fn_names]
        mov     rax, [fn_count]
        mov     edx, 32
        jmp     find_in_table

fn_add:
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r12, rsi
        mov     r13, rcx
        mov     r14, rdx
        mov     r15, r8
        mov     rax, [fn_count]
        cmp     rax, 1024
        jae     .limit
        mov     rdi, rax
        shl     rdi, 5
        lea     rdx, [fn_names]
        add     rdi, rdx
        mov     rsi, r12
        mov     rcx, r13
        call    name_store
        mov     rax, [fn_count]
        mov     [fn_arity + rax*8], r14
        mov     [fn_ret + rax*8], r15
        inc     qword [fn_count]
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.limit:
        lea     rsi, [err_vars]
        jmp     fail

; ------------------------------------------------------------
;  поля и методы типов (128 типов, по 32 поля/метода, имя 32 байта)
;  индекс = ti*32 + j; имена: ti*1024 + j*32
; ------------------------------------------------------------
field_find:                     ; rax=typecode, rsi=name, rcx=len -> rax=index or -1
        cmp     rax, TY_USER
        jb      .none
        sub     rax, TY_USER
        push    rsi
        push    rcx
        mov     rdx, rax
        shl     rdx, 10
        lea     rdi, [ty_fnames]
        add     rdi, rdx
        pop     rcx
        pop     rsi
        push    rax
        mov     rax, [ty_nfields + rax*8]
        mov     edx, 32
        call    find_in_table
        pop     rdx
        ret
.none:
        mov     rax, -1
        ret

method_find:                    ; rax=typecode, rsi=name, rcx=len -> rax=index or -1
        cmp     rax, TY_USER
        jb      .none
        sub     rax, TY_USER
        push    rsi
        push    rcx
        mov     rdx, rax
        shl     rdx, 10
        lea     rdi, [ty_mnames]
        add     rdi, rdx
        pop     rcx
        pop     rsi
        push    rax
        mov     rax, [ty_nmethods + rax*8]
        mov     edx, 32
        call    find_in_table
        pop     rdx
        ret
.none:
        mov     rax, -1
        ret

field_add:                      ; rax=ti, rsi=name, rcx=len, rdx=ftype -> rax=index
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r12, rax                ; ti
        mov     r13, rsi
        mov     r14, rcx
        mov     r15, rdx
        mov     rax, [ty_nfields + r12*8]
        cmp     rax, 32
        jae     .limit
        mov     rdi, r12
        shl     rdi, 10
        lea     rdx, [ty_fnames]
        add     rdi, rdx
        mov     rdx, rax
        shl     rdx, 5
        add     rdi, rdx
        mov     rsi, r13
        mov     rcx, r14
        call    name_store
        mov     rax, [ty_nfields + r12*8]
        mov     rcx, r12
        shl     rcx, 5
        add     rcx, rax
        mov     [ty_ftypes + rcx*8], r15
        ; смещение: 8*nfields + (isclass ? 8 : 0)
        mov     rdx, rax
        shl     rdx, 3
        cmp     qword [ty_isclass + r12*8], 0
        je      .nohead
        add     rdx, 8
.nohead:
        mov     [ty_foffs + rcx*8], rdx
        inc     qword [ty_nfields + r12*8]
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.limit:
        lea     rsi, [err_limit]
        jmp     fail_line

method_add:                     ; rax=ti, rsi=name, rcx=len, rdx=arity, r8=ret, r9=label -> rax=midx
        push    r12
        push    r13
        push    r14
        push    r15
        push    rbx
        mov     r12, rax
        mov     r13, rsi
        mov     r14, rcx
        mov     r15, rdx
        mov     rbx, r8
        push    r9
        mov     rax, [ty_nmethods + r12*8]
        cmp     rax, 32
        jae     .limit
        mov     rdi, r12
        shl     rdi, 10
        lea     rdx, [ty_mnames]
        add     rdi, rdx
        mov     rdx, rax
        shl     rdx, 5
        add     rdi, rdx
        mov     rsi, r13
        mov     rcx, r14
        call    name_store
        mov     rax, [ty_nmethods + r12*8]
        mov     rcx, r12
        shl     rcx, 5
        add     rcx, rax
        pop     r9
        mov     [ty_mlabels + rcx*8], r9
        mov     [ty_marity + rcx*8], r15
        mov     [ty_mret + rcx*8], rbx
        mov     qword [ty_mown + rcx*8], 1
        inc     qword [ty_nmethods + r12*8]
        pop     rbx
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.limit:
        lea     rsi, [err_limit]
        jmp     fail_line

; ============================================================
;  emit-хелперы
; ============================================================

emit_push_rax:
        inc     qword [eval_depth]
        lea     rsi, [str_push_rax]
        jmp     emit_code

emit_pop_rcx:
        dec     qword [eval_depth]
        lea     rsi, [str_pop_rcx]
        jmp     emit_code

emit_pop_rbx:
        dec     qword [eval_depth]
        lea     rsi, [str_pop_rbx_s]
        jmp     emit_code

;  emit_pop_reg: rdx = указатель на имя регистра
emit_pop_reg:
        dec     qword [eval_depth]
        sub     rsp, 40
        mov     [tmp_ptr], rdx
        lea     rsi, [str_pop_pre]
        call    emit_str
        mov     rsi, [tmp_ptr]
        call    emit_str
        call    emit_nl
        add     rsp, 40
        ret

;  emit_field_rbx_rcx: rax = offset -> "mov [rbx + off], rcx"
emit_field_rbx_rcx:
        sub     rsp, 40
        mov     [tmp_val], rax
        lea     rsi, [str_frbx_rcx_pre]
        call    emit_str
        mov     rax, [tmp_val]
        call    emit_int
        lea     rsi, [str_frbx_rcx_post]
        call    emit_str
        call    emit_nl
        add     rsp, 40
        ret

emit_mov_rbx_rax:
        sub     rsp, 40
        lea     rsi, [str_mov_rbx_rax_s]
        call    emit_code
        add     rsp, 40
        ret

;  emit_align_for_call: выделяет 32 байта shadow space (+8 для выравнивания,
;  если глубина стека нечётная). Возвращает rax = 32 или 40 (сколько добавить).
emit_align_for_call:
        sub     rsp, 40
        mov     rax, [eval_depth]
        and     rax, 1
        jz      .even
        lea     rsi, [str_sub40]
        call    emit_code
        mov     qword [tmp_val], 40
        jmp     .done
.even:
        lea     rsi, [str_sub32]
        call    emit_code
        mov     qword [tmp_val], 32
.done:
        mov     rax, [tmp_val]
        add     rsp, 40
        ret

;  emit_call_stack: rax = label id, rdx = 0(f_)/1(m_), rcx = nargs (всего на стеке)
emit_call_stack:
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r12, rax
        mov     r13, rdx
        mov     r14, rcx
        call    emit_align_for_call
        mov     r15, rax
        mov     rax, r12
        test    r13, r13
        jnz     .method
        call    emit_call_f
        jmp     .after
.method:
        call    emit_call_m
.after:
        test    r15, r15
        jz      .noa
        mov     rax, r15
        call    emit_add_rsp
.noa:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret

;  emit_call_virtual: rax = midx, rdx = nargs (не используется, аргументы уже сняты)
emit_call_virtual:
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r12, rax
        mov     r13, rdx
        call    emit_align_for_call
        mov     r14, rax
        mov     rax, r12
        call    emit_call_vtable
        test    r14, r14
        jz      .noa
        mov     rax, r14
        call    emit_add_rsp
.noa:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret

;  emit_call_aligned: rax = label id, rdx = 0(f_)/1(m_), rcx = nargs (не используется)
emit_call_aligned:
        jmp     emit_call_stack

;  emit_prologue: rdi = nparams, rsi = is_method (аргументы на стеке)
emit_prologue:
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r12, rdi                ; nparams
        mov     r13, rsi                ; is_method
        lea     rsi, [str_push_rbp]
        call    emit_code
        lea     rsi, [str_mov_rbp_rsp]
        call    emit_code
        lea     rsi, [str_sub_rsp512]
        call    emit_code
        lea     rsi, [str_xor_eax]
        call    emit_code
        xor     r14, r14
.zero:
        cmp     r14, 256
        jae     .args
        mov     rax, r14
        lea     rdx, [str_store_rax]
        call    emit_slot_store
        inc     r14
        jmp     .zero
.args:
        test    r13, r13
        jnz     .method_args
        xor     r14, r14
.floop:
        cmp     r14, r12
        jae     .done
        mov     rax, r14
        lea     rcx, [arg_regs]
        mov     rdx, [rcx + r14*8]
        call    emit_store_arg
        inc     r14
        jmp     .floop
.method_args:
        ; self: slot 0 <- rdi
        xor     eax, eax
        lea     rdx, [reg_rdi]
        call    emit_store_arg
        xor     r14, r14
.mloop:
        cmp     r14, r12
        jae     .done
        mov     rax, r14
        inc     rax
        lea     rcx, [arg_regs]
        mov     rdx, [rcx + r14*8 + 8]
        call    emit_store_arg
        inc     r14
        jmp     .mloop
.done:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret

emit_epilogue:
        sub     rsp, 40
        lea     rsi, [str_mov_rsp_rbp]
        call    emit_code
        lea     rsi, [str_pop_rbp]
        call    emit_code
        lea     rsi, [str_ret_s]
        call    emit_code
        add     rsp, 40
        ret

emit_xor_eax:
        sub     rsp, 40
        lea     rsi, [str_xor_eax]
        call    emit_code
        add     rsp, 40
        ret
