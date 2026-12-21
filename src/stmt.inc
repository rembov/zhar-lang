; ============================================================
;  stmt.inc - операторы, объявления, функции, типы
; ============================================================

; ------------------------------------------------------------
;  expect_sym: rax = код символа
; ------------------------------------------------------------
expect_sym:
        push    r12
        mov     r12, rax
        cmp     qword [tok_kind], 3
        jne     .err
        cmp     [tok_sym], r12
        jne     .err
        call    next_token
        pop     r12
        ret
.err:
        lea     rsi, [err_syntax]
        jmp     fail_line

; ------------------------------------------------------------
;  стек меток
; ------------------------------------------------------------
new_label:
        inc     qword [label_id]
        mov     rax, [label_id]
        ret

lbl_push:
        mov     rcx, [lbl_sp]
        lea     rdx, [lbl_stack]
        mov     [rdx + rcx*8], rax
        inc     rcx
        mov     [lbl_sp], rcx
        ret

lbl_pop:
        dec     qword [lbl_sp]
        mov     rcx, [lbl_sp]
        lea     rdx, [lbl_stack]
        mov     rax, [rdx + rcx*8]
        ret

lbl_peek0:
        mov     rcx, [lbl_sp]
        dec     rcx
        lea     rdx, [lbl_stack]
        mov     rax, [rdx + rcx*8]
        ret

lbl_peek1:
        mov     rcx, [lbl_sp]
        sub     rcx, 2
        lea     rdx, [lbl_stack]
        mov     rax, [rdx + rcx*8]
        ret

; ------------------------------------------------------------
;  resolve_type_tok: текущий токен — имя типа -> rax = код типа
; ------------------------------------------------------------
resolve_type_tok:
        cmp     qword [tok_kind], 3
        jne     .ident
        cmp     qword [tok_sym], 30
        je      .emptyarr
        cmp     qword [tok_sym], 28
        jne     .syntax
        ; []elem — тип массива
        call    next_token
        cmp     qword [tok_kind], 3
        jne     .syntax
        cmp     qword [tok_sym], 29
        jne     .syntax
        call    next_token
        call    resolve_type_tok
        mov     rdi, rax
        call    array_type_get
        ret
.emptyarr:
        call    next_token
        call    resolve_type_tok
        mov     rdi, rax
        call    array_type_get
        ret
.ident:
        cmp     qword [tok_kind], 2
        jne     .syntax
        mov     rsi, tok_name
        mov     rcx, [tok_nlen]
        call    type_find
        cmp     rax, -1
        je      .undef
        ret
.undef:
        lea     rsi, [err_undef]
        jmp     fail_line
.syntax:
        lea     rsi, [err_syntax]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_program
; ------------------------------------------------------------
parse_program:
.loop:
        cmp     qword [tok_kind], 0
        je      .done
        call    parse_stmt
        jmp     .loop
.done:
        ret

; ------------------------------------------------------------
;  parse_block: { stmt* }
; ------------------------------------------------------------
parse_block:
        mov     eax, 6
        call    expect_sym
.loop:
        cmp     qword [tok_kind], 0
        je      .err
        cmp     qword [tok_kind], 3
        jne     .stmt
        cmp     qword [tok_sym], 7
        je      .done
.stmt:
        call    parse_stmt
        jmp     .loop
.done:
        call    next_token
        ret
.err:
        lea     rsi, [err_syntax]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_stmt
; ------------------------------------------------------------
parse_stmt:
        push    r12
        push    r13
        push    r14
        push    r15
        cmp     qword [tok_kind], 3
        je      .sym
        cmp     qword [tok_kind], 2
        je      .ident
        jmp     .syntax
.sym:
        mov     rax, [tok_sym]
        cmp     rax, 2
        je      .print
        cmp     rax, 3
        je      .if
        cmp     rax, 5
        je      .while
        cmp     rax, 6
        je      .block
        cmp     rax, 23
        je      .ret
        cmp     rax, 24
        je      .fndef
        cmp     rax, 25
        je      .typedef
        cmp     rax, 26
        je      .typedef
        jmp     .syntax
.print:
        call    parse_print
        jmp     .done
.if:
        call    parse_if
        jmp     .done
.while:
        call    parse_while
        jmp     .done
.block:
        call    parse_block
        jmp     .done
.ret:
        call    parse_return
        jmp     .done
.fndef:
        call    parse_fn_def
        jmp     .done
.typedef:
        call    parse_type_def
        jmp     .done

.ident:
        lea     rdi, [stmt_name]
        call    copy_tok_to
        mov     [stmt_nlen], rax
        ; ключевые слова-операторы
        lea     rdi, [str_kw_break]
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    name_match
        test    rax, rax
        jnz     .break
        lea     rdi, [str_kw_continue]
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    name_match
        test    rax, rax
        jnz     .continue
        lea     rdi, [str_kw_for]
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    name_match
        test    rax, rax
        jnz     .for
        call    peek_token
        cmp     qword [tok_kind], 2
        je      .typed
        cmp     qword [tok_kind], 3
        jne     .syntax
        mov     rax, [tok_sym]
        cmp     rax, 1
        je      .assign
        cmp     rax, 8
        je      .call
        cmp     rax, 21
        je      .member
        cmp     rax, 28
        je      .index
        cmp     rax, 30
        je      .typed
        jmp     .syntax
.break:
        cmp     qword [loop_sp], 0
        je      .syntax
        call    next_token
        mov     rcx, [loop_sp]
        dec     rcx
        lea     rdx, [brk_stack]
        mov     rax, [rdx + rcx*8]
        call    emit_jmp
        jmp     .done
.continue:
        cmp     qword [loop_sp], 0
        je      .syntax
        call    next_token
        mov     rcx, [loop_sp]
        dec     rcx
        lea     rdx, [cont_stack]
        mov     rax, [rdx + rcx*8]
        call    emit_jmp
        jmp     .done
.for:
        call    parse_for
        jmp     .done
.index:
        call    parse_index_stmt
        jmp     .done
.typed:
        ; x TYPE <- expr
        call    resolve_type_tok
        mov     r12, rax
        call    next_token
        mov     eax, 1
        call    expect_sym
        call    parse_expr
        mov     rcx, r12
        call    check_assign
        call    declare_typed
        jmp     .done
.assign:
        call    next_token              ; съесть <-
        call    parse_expr
        cmp     rax, 3
        je      .typeerr
        mov     r12, rax
        call    assign_untyped
        jmp     .done
.call:
        call    parse_call_stmt
        jmp     .done
.member:
        call    parse_member_stmt
        jmp     .done

.done:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.syntax:
        lea     rsi, [err_syntax]
        jmp     fail_line
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_print: ! expr
; ------------------------------------------------------------
parse_print:
        push    r12
        push    r13
        call    next_token
        call    parse_expr
        mov     r12, rax
        cmp     r12, 3
        je      .typeerr
        cmp     r12, TY_STR
        je      .str
        cmp     r12, TY_FLOAT
        je      .flt
        cmp     r12, TY_ARR
        jae     .arr
        cmp     r12, 2
        jae     .typeerr
        lea     rdx, [str_call_print_int]
        call    emit_runtime_call
        pop     r13
        pop     r12
        ret
.str:
        lea     rdx, [str_call_print_str]
        call    emit_runtime_call
        pop     r13
        pop     r12
        ret
.flt:
        lea     rdx, [str_call_print_float]
        call    emit_runtime_call
        pop     r13
        pop     r12
        ret
.arr:
        call    emit_push_rax
        mov     rax, r12
        call    arr_kind_code
        mov     r13, rax
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        mov     rax, r13
        lea     rdx, [reg_rsi]
        call    emit_mov_reg_imm
        lea     rdx, [str_call_print_arr]
        call    emit_runtime_call
        pop     r13
        pop     r12
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_if: ? expr { } [: { }]
; ------------------------------------------------------------
parse_if:
        call    next_token
        call    parse_expr
        cmp     rax, 2
        jae     .typeerr
        lea     rsi, [str_test]
        call    emit_code
        call    new_label
        call    lbl_push                ; else
        call    new_label
        call    lbl_push                ; end
        call    lbl_peek1
        call    emit_jz
        call    parse_block
        call    lbl_peek0
        call    emit_jmp
        call    lbl_peek1
        call    emit_label
        cmp     qword [tok_kind], 3
        jne     .noelse
        cmp     qword [tok_sym], 4
        jne     .noelse
        call    next_token
        call    parse_block
.noelse:
        call    lbl_pop
        call    emit_label
        call    lbl_pop
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_while: @ expr { }
; ------------------------------------------------------------
parse_while:
        push    r12
        call    next_token
        call    new_label
        call    lbl_push                ; start
        call    new_label
        call    lbl_push                ; end
        mov     r12, [loop_sp]
        call    lbl_peek0
        lea     rdx, [brk_stack]
        mov     [rdx + r12*8], rax
        call    lbl_peek1
        lea     rdx, [cont_stack]
        mov     [rdx + r12*8], rax
        inc     qword [loop_sp]
        call    lbl_peek1
        call    emit_label
        call    parse_expr
        cmp     rax, 2
        jae     .typeerr
        lea     rsi, [str_test]
        call    emit_code
        call    lbl_peek0
        call    emit_jz
        call    parse_block
        dec     qword [loop_sp]
        call    lbl_peek1
        call    emit_jmp
        call    lbl_pop
        call    emit_label
        call    lbl_pop
        pop     r12
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  make_hidden_name: rax = id, dl = суффикс -> for_name, rax = длина
; ------------------------------------------------------------
make_hidden_name:
        push    rbx
        mov     r8, rdx
        lea     rdi, [for_name]
        mov     byte [rdi], '#'
        inc     rdi
        lea     rsi, [err_numbuf + 31]
        mov     byte [rsi], 0
        mov     rbx, 10
.d:
        xor     edx, edx
        div     rbx
        add     dl, '0'
        dec     rsi
        mov     [rsi], dl
        test    rax, rax
        jnz     .d
.cp:
        mov     al, [rsi]
        test    al, al
        jz      .endcp
        mov     [rdi], al
        inc     rdi
        inc     rsi
        jmp     .cp
.endcp:
        mov     [rdi], r8b
        inc     rdi
        mov     byte [rdi], 0
        lea     rax, [for_name]
        mov     rcx, rdi
        sub     rcx, rax
        mov     rax, rcx
        pop     rbx
        ret

; ------------------------------------------------------------
;  for_add_var: rsi=имя, rcx=длина, rdx=тип -> rax = индекс (глобальный или локальный)
; ------------------------------------------------------------
for_add_var:
        cmp     qword [for_is_global], 0
        je      .local
        push    rsi
        push    rcx
        push    rdx
        call    global_find
        cmp     rax, -1
        je      .gnew
        add     rsp, 24
        ret
.gnew:
        pop     rdx
        pop     rcx
        pop     rsi
        jmp     global_add
.local:
        jmp     local_add

;  emit_for_load: rax = индекс -> значение в rax
emit_for_load:
        cmp     qword [for_is_global], 0
        je      .loc
        jmp     emit_load_var
.loc:
        jmp     emit_slot_load_rax

;  emit_for_store: rax = индекс, значение в rax
emit_for_store:
        cmp     qword [for_is_global], 0
        je      .loc
        jmp     emit_store_var
.loc:
        lea     rdx, [str_store_rax]
        jmp     emit_slot_store

; ------------------------------------------------------------
;  parse_for: for имя in массив { тело }
;  текущий токен — идентификатор "for"
; ------------------------------------------------------------
parse_for:
        push    r12
        push    r13
        push    r14
        push    r15
        call    next_token               ; съесть 'for'
        cmp     qword [tok_kind], 2
        jne     .syntax
        lea     rdi, [for_var]
        call    copy_tok_to
        mov     [for_varlen], rax
        call    next_token
        cmp     qword [tok_kind], 2
        jne     .syntax
        lea     rdi, [str_kw_in]
        lea     rsi, [tok_name]
        mov     rcx, [tok_nlen]
        call    name_match
        test    rax, rax
        jz      .syntax
        call    next_token
        call    parse_expr
        cmp     rax, TY_ARR
        jb      .typeerr
        mov     r13, rax                ; тип массива
        xor     eax, eax
        cmp     qword [cur_fn], -1
        jne     .scope_set
        cmp     qword [cur_is_method], 0
        jne     .scope_set
        mov     eax, 1
.scope_set:
        mov     [for_is_global], rax
        push    qword [loc_count]
        push    qword [frame_slots]
        call    new_label
        mov     r12, rax                ; id для скрытых имён
        ; скрытая переменная массива
        mov     rax, r12
        mov     edx, 'a'
        call    make_hidden_name
        lea     rsi, [for_name]
        mov     rcx, rax
        mov     rdx, r13
        call    for_add_var
        push    rax                     ; индекс переменной (массив)
        call    emit_for_store
        ; скрытая переменная индекса
        mov     rax, r12
        mov     edx, 'i'
        call    make_hidden_name
        lea     rsi, [for_name]
        mov     rcx, rax
        mov     rdx, TY_INT
        call    for_add_var
        push    rax
        call    emit_xor_eax
        mov     rax, [rsp]
        call    emit_for_store
        ; видимая переменная цикла
        mov     rax, r13
        call    array_elem
        mov     rdx, rax
        lea     rsi, [for_var]
        mov     rcx, [for_varlen]
        call    for_add_var
        push    rax                     ; [rsp] = var slot, [rsp+8] = idx slot, [rsp+16] = arr slot
                                        ; [rsp+24] = frame_slots, [rsp+32] = loc_count
        ; метки
        call    new_label
        mov     r12, rax                ; cond
        call    new_label
        mov     r13, rax                ; inc/continue
        call    new_label
        mov     r14, rax                ; end
        mov     r15, [loop_sp]
        lea     rdx, [brk_stack]
        mov     [rdx + r15*8], r14
        lea     rdx, [cont_stack]
        mov     [rdx + r15*8], r13
        inc     qword [loop_sp]
        ; cond: rcx = idx; rax = len(arr); cmp rcx, rax; jge end
        mov     rax, r12
        call    emit_label
        mov     rax, [rsp + 8]
        call    emit_for_load
        lea     rsi, [str_mov_rcx_rax]
        call    emit_code
        mov     rax, [rsp + 16]
        call    emit_for_load
        lea     rsi, [str_load_len_rax]
        call    emit_code
        lea     rsi, [str_cmp_rcx_rax]
        call    emit_code
        mov     rax, r14
        lea     rdx, [str_jge_pre]
        call    emit_jump_pre
        ; тело: var = arr[idx]
        mov     rax, [rsp + 16]
        call    emit_for_load
        lea     rsi, [str_mov_rdi_rax_s]
        call    emit_code
        mov     rax, [rsp + 8]
        call    emit_for_load
        lea     rsi, [str_mov_rsi_rax_s]
        call    emit_code
        lea     rdx, [str_call_arr_get]
        call    emit_runtime_call
        mov     rax, [rsp]
        call    emit_for_store
        call    parse_block
        ; inc: idx = idx + 1; jmp cond
        mov     rax, r13
        call    emit_label
        mov     rax, [rsp + 8]
        call    emit_for_load
        call    emit_inc_rax
        mov     rax, [rsp + 8]
        call    emit_for_store
        mov     rax, r12
        call    emit_jmp
        mov     rax, r14
        call    emit_label
        dec     qword [loop_sp]
        mov     rax, [rsp + 24]
        mov     [frame_slots], rax
        mov     rax, [rsp + 32]
        mov     [loc_count], rax
        add     rsp, 40
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.syntax:
        lea     rsi, [err_syntax]
        jmp     fail_line
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_return: ^ [expr]
; ------------------------------------------------------------
parse_return:
        call    next_token
        cmp     qword [cur_fn], -1
        jne     .inside
        cmp     qword [cur_is_method], 0
        jne     .inside
        jmp     .syntax
.inside:
        cmp     qword [tok_kind], 0
        je      .empty
        cmp     qword [tok_kind], 3
        jne     .value
        cmp     qword [tok_sym], 7
        je      .empty
.value:
        cmp     qword [cur_ret_type], 3
        je      .typeerr
        call    parse_expr
        mov     rcx, [cur_ret_type]
        call    check_assign
        mov     rax, [cur_ret_lbl]
        call    emit_jmp
        ret
.empty:
        cmp     qword [cur_ret_type], 3
        jne     .typeerr
        call    emit_xor_eax
        mov     rax, [cur_ret_lbl]
        call    emit_jmp
        ret
.syntax:
        lea     rsi, [err_syntax]
        jmp     fail_line
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  declare_typed: r12 = объявленный тип; имя в stmt_name
; ------------------------------------------------------------
declare_typed:
        push    r13
        push    r14
        mov     r13, r12
        cmp     qword [cur_fn], -1
        jne     .local_scope
        cmp     qword [cur_is_method], 0
        jne     .local_scope
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    global_find
        cmp     rax, -1
        je      .g_new
        mov     r14, rax
        mov     rax, [g_types + r14*8]
        mov     rcx, r13
        call    check_assign
        mov     rax, r14
        call    emit_store_var
        jmp     .done
.g_new:
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        mov     rdx, r13
        call    global_add
        call    emit_store_var
        jmp     .done
.local_scope:
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    local_find
        cmp     rax, -1
        je      .l_new
        mov     r14, rax
        mov     rax, [loc_types + r14*8]
        mov     rcx, r13
        call    check_assign
        mov     rax, [loc_slots + r14*8]
        lea     rdx, [str_store_rax]
        call    emit_slot_store
        jmp     .done
.l_new:
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        mov     rdx, r13
        call    local_add
        mov     r14, rax
        mov     rax, [loc_slots + r14*8]
        lea     rdx, [str_store_rax]
        call    emit_slot_store
.done:
        pop     r14
        pop     r13
        ret

; ------------------------------------------------------------
;  assign_untyped: r12 = тип выражения; имя в stmt_name
; ------------------------------------------------------------
assign_untyped:
        push    r13
        push    r14
        mov     r13, r12
        cmp     qword [cur_fn], -1
        jne     .local_scope
        cmp     qword [cur_is_method], 0
        jne     .local_scope
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    global_find
        cmp     rax, -1
        je      .g_new
        mov     r14, rax
        mov     rax, [g_types + r14*8]
        mov     rcx, r13
        call    check_assign
        mov     rax, r14
        call    emit_store_var
        jmp     .done
.g_new:
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        mov     rdx, r13
        call    global_add
        call    emit_store_var
        jmp     .done
.local_scope:
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    local_find
        cmp     rax, -1
        je      .try_field
        mov     r14, rax
        mov     rax, [loc_types + r14*8]
        mov     rcx, r13
        call    check_assign
        mov     rax, [loc_slots + r14*8]
        lea     rdx, [str_store_rax]
        call    emit_slot_store
        jmp     .done
.try_field:
        cmp     qword [cur_is_method], 0
        je      .try_global
        mov     rax, [cur_type]
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    field_find
        cmp     rax, -1
        je      .try_global
        mov     r14, rax
        mov     rax, [cur_type]
        sub     rax, TY_USER
        shl     rax, 5
        add     rax, r14
        mov     rax, [ty_ftypes + rax*8]
        mov     rcx, r13
        call    check_assign
        xor     eax, eax
        call    emit_slot_load_rbx
        mov     rax, [cur_type]
        sub     rax, TY_USER
        shl     rax, 5
        add     rax, r14
        mov     rax, [ty_foffs + rax*8]
        call    emit_field_rbx
        jmp     .done
.try_global:
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    global_find
        cmp     rax, -1
        je      .l_new
        mov     r14, rax
        mov     rax, [g_types + r14*8]
        mov     rcx, r13
        call    check_assign
        mov     rax, r14
        call    emit_store_var
        jmp     .done
.l_new:
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        mov     rdx, r13
        call    local_add
        mov     r14, rax
        mov     rax, [loc_slots + r14*8]
        lea     rdx, [str_store_rax]
        call    emit_slot_store
.done:
        pop     r14
        pop     r13
        ret

; ------------------------------------------------------------
;  parse_call_stmt: имя(...) как оператор
; ------------------------------------------------------------
parse_call_stmt:
        push    r12
        lea     rdi, [tname_buf]
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    name_store
        mov     [tname_len], rax
        call    parse_builtin
        cmp     rax, -1
        jne     .done
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    fn_find
        cmp     rax, -1
        je      .undef
        call    parse_call_fn
.done:
        pop     r12
        ret
.undef:
        lea     rsi, [err_undef]
        jmp     fail_line

; ------------------------------------------------------------
;  load_base_var: имя в stmt_name -> r13 = тип, значение в rax
; ------------------------------------------------------------
load_base_var:
        push    r12
        push    r14
        cmp     qword [cur_is_method], 0
        je      .not_self
        lea     rdi, [str_self]
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    name_match
        test    rax, rax
        jnz     .self
.not_self:
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    local_find
        cmp     rax, -1
        je      .field
        mov     r14, rax
        mov     rax, [loc_slots + r14*8]
        call    emit_slot_load_rax
        mov     r13, [loc_types + r14*8]
        jmp     .out
.self:
        xor     eax, eax
        call    emit_slot_load_rax
        mov     r13, [cur_type]
        jmp     .out
.field:
        cmp     qword [cur_is_method], 0
        je      .global
        mov     rax, [cur_type]
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    field_find
        cmp     rax, -1
        je      .global
        mov     r14, rax
        xor     eax, eax
        call    emit_slot_load_rax
        mov     rax, [cur_type]
        sub     rax, TY_USER
        shl     rax, 5
        add     rax, r14
        mov     rdx, [ty_foffs + rax*8]
        mov     rcx, [ty_ftypes + rax*8]
        push    rcx
        mov     rax, rdx
        call    emit_field_rax
        pop     r13
        jmp     .out
.global:
        lea     rsi, [stmt_name]
        mov     rcx, [stmt_nlen]
        call    global_find
        cmp     rax, -1
        je      .undef
        mov     r14, rax
        call    emit_load_var
        mov     r13, [g_types + r14*8]
.out:
        pop     r14
        pop     r12
        ret
.undef:
        lea     rsi, [err_undef]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_index_chain: r13 = тип контейнера, значение в rax, токен '['
;  цепочка индексов, последний — с присваиванием '<-'
; ------------------------------------------------------------
parse_index_chain:
        push    r12
        push    r13
        push    r14
        push    r15
.loop:
        mov     eax, 28
        call    expect_sym
        call    emit_push_rax           ; контейнер
        call    parse_expr
        cmp     rax, 2
        jae     .typeerr
        mov     eax, 29
        call    expect_sym
        cmp     r13, TY_STR
        je      .str
        cmp     r13, TY_ARR
        jb      .typeerr
        mov     rax, r13
        call    array_elem
        mov     r14, rax
        jmp     .after_elem
.str:
        mov     r14, TY_INT
.after_elem:
        cmp     qword [tok_kind], 3
        jne     .final
        mov     rax, [tok_sym]
        cmp     rax, 28
        je      .more_index
        cmp     rax, 21
        je      .member
        jmp     .final
.more_index:
        cmp     r14, TY_ARR
        jb      .typeerr
        lea     rsi, [str_mov_rsi_rax_s]
        call    emit_code
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        lea     rdx, [str_call_arr_get]
        call    emit_runtime_call
        mov     r13, r14
        jmp     .loop
.member:
        cmp     r14, TY_USER
        jb      .typeerr
        cmp     r14, TY_ARR
        jae     .typeerr
        lea     rsi, [str_mov_rsi_rax_s]
        call    emit_code
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        lea     rdx, [str_call_arr_get]
        call    emit_runtime_call
        mov     r13, r14
        call    parse_member_tail
        jmp     .done
.final:
        call    emit_push_rax           ; индекс
        mov     eax, 1
        call    expect_sym              ; '<-'
        call    parse_expr
        mov     rcx, r14
        call    check_assign
        lea     rsi, [str_mov_rdx_rax_s]
        call    emit_code
        lea     rdx, [reg_rsi]
        call    emit_pop_reg
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        cmp     r13, TY_STR
        je      .setstr
        lea     rdx, [str_call_arr_set]
        call    emit_runtime_call
        jmp     .done
.setstr:
        lea     rdx, [str_call_str_set]
        call    emit_runtime_call
.done:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_index_stmt: имя[...] <- expr
; ------------------------------------------------------------
parse_index_stmt:
        push    r12
        push    r13
        push    r14
        push    r15
        call    load_base_var
        call    parse_index_chain
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret

; ------------------------------------------------------------
;  parse_member_stmt: base.поле... <- expr | base.метод(...) | base.поле[i] <- expr
; ------------------------------------------------------------
parse_member_stmt:
        push    r12
        push    r13
        push    r14
        push    r15
        call    load_base_var
        call    parse_member_tail
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret

; ------------------------------------------------------------
;  parse_member_tail: r13 = тип, rax = значение; текущий токен '.'
; ------------------------------------------------------------
parse_member_tail:
        push    r12
        push    r13
        push    r14
        push    r15
.member:
        call    next_token
        cmp     qword [tok_kind], 2
        jne     .syntax
        lea     rdi, [mem_name]
        call    copy_tok_to
        mov     [mem_nlen], rax
        call    next_token
        cmp     r13, TY_USER
        jb      .typeerr
        cmp     r13, TY_ARR
        jae     .typeerr
        cmp     qword [tok_kind], 3
        jne     .not_method
        cmp     qword [tok_sym], 8
        jne     .not_method
        ; вызов метода как оператор
        mov     r14, r13                ; тип
        mov     rax, r13
        lea     rsi, [mem_name]
        mov     rcx, [mem_nlen]
        call    method_find
        cmp     rax, -1
        je      .undef
        mov     r15, rax
        mov     rcx, r14
        sub     rcx, TY_USER
        shl     rcx, 5
        add     rcx, r15
        mov     r12, [ty_mlabels + rcx*8]
        mov     [m_label_tmp], r12
        mov     rax, [ty_marity + rcx*8]
        mov     [m_arity_tmp], rax
        push    rcx
        call    emit_push_rax           ; self
        pop     rcx
        push    rcx
        imul    rax, rcx, 40
        lea     r13, [m_args + rax]
        mov     r12, [m_arity_tmp]
        call    parse_args
        pop     rcx                     ; индекс метаданных
        push    rcx
        mov     rdi, [m_arity_tmp]
        call    pop_args_method
        pop     rcx
        mov     rax, r14
        sub     rax, TY_USER
        cmp     qword [ty_isclass + rax*8], 0
        je      .mstatic
        call    emit_load_vtable_rdi
        mov     rax, r15
        mov     rdx, [m_arity_tmp]
        inc     rdx
        call    emit_call_virtual
        jmp     .done
.mstatic:
        mov     rax, [m_label_tmp]
        mov     edx, 1
        mov     rcx, [m_arity_tmp]
        inc     rcx
        call    emit_call_aligned
        jmp     .done
.not_method:
        mov     rax, r13
        lea     rsi, [mem_name]
        mov     rcx, [mem_nlen]
        call    field_find
        cmp     rax, -1
        je      .undef
        mov     r15, rax
        mov     r14, r13
        sub     r14, TY_USER
        shl     r14, 5
        add     r14, r15
        mov     rdx, [ty_foffs + r14*8]
        mov     r14, [ty_ftypes + r14*8] ; тип поля
        ; в rax (сгенерированном) — указатель на объект
        push    rdx                     ; смещение поля
        cmp     qword [tok_kind], 3
        jne     .syntax
        mov     rax, [tok_sym]
        cmp     rax, 1
        je      .store
        cmp     rax, 21
        je      .intermediate
        cmp     rax, 28
        je      .index
        jmp     .syntax
.index:
        pop     rdx
        mov     rax, rdx
        call    emit_field_rax          ; значение поля (массив/строка)
        mov     r13, r14
        call    parse_index_chain
        jmp     .done
.store:
        call    emit_push_rax           ; указатель на объект
        call    next_token              ; съесть <-
        call    parse_expr
        mov     rcx, r14
        call    check_assign
        call    emit_pop_rbx
        pop     rax                     ; смещение поля
        call    emit_field_rbx
        jmp     .done
.intermediate:
        pop     rax
        call    emit_field_rax
        mov     r13, r14
        jmp     .member
.done:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.syntax:
        lea     rsi, [err_syntax]
        jmp     fail_line
.undef:
        lea     rsi, [err_undef]
        jmp     fail_line
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_params: ( имя тип, имя тип, ... ) -> param_names/lens/types/n
; ------------------------------------------------------------
parse_params:
        push    r12
        push    r13
        mov     eax, 8
        call    expect_sym
        mov     qword [param_n], 0
.loop:
        cmp     qword [tok_kind], 3
        jne     .param
        cmp     qword [tok_sym], 9
        je      .done
.param:
        mov     rax, [param_n]
        cmp     rax, 6
        jae     .limit
        cmp     qword [tok_kind], 2
        jne     .syntax
        mov     rax, [param_n]
        shl     rax, 6
        lea     rdi, [param_names + rax]
        call    copy_tok_to
        mov     rcx, [param_n]
        mov     [param_lens + rcx*8], rax
        ; проверка дубликата имени параметра
        mov     r13, [param_n]
        xor     r12, r12
.dupchk:
        cmp     r12, r13
        jae     .dupdone
        mov     rax, r12
        shl     rax, 6
        lea     rdi, [param_names + rax]
        mov     rax, r13
        shl     rax, 6
        lea     rsi, [param_names + rax]
        mov     rcx, [param_lens + r13*8]
        call    name_match
        test    rax, rax
        jnz     .redef
        inc     r12
        jmp     .dupchk
.dupdone:
        call    next_token
        cmp     qword [tok_kind], 2
        je      .typeok
        cmp     qword [tok_kind], 3
        jne     .syntax
        mov     rax, [tok_sym]
        cmp     rax, 28
        je      .typeok
        cmp     rax, 30
        jne     .syntax
.typeok:
        call    resolve_type_tok
        cmp     rax, 3
        je      .typeerr
        mov     rcx, [param_n]
        mov     [param_types + rcx*8], rax
        inc     qword [param_n]
        call    next_token
        cmp     qword [tok_kind], 3
        jne     .syntax
        cmp     qword [tok_sym], 22
        jne     .loop
        call    next_token
        jmp     .loop
.done:
        call    next_token
        pop     r13
        pop     r12
        ret
.redef:
        lea     rsi, [err_redef]
        jmp     fail_line
.syntax:
        lea     rsi, [err_syntax]
        jmp     fail_line
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line
.limit:
        lea     rsi, [err_limit]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_fn_def: ~ имя(параметры) [-> тип] { тело }
; ------------------------------------------------------------
parse_fn_def:
        push    r12
        push    r13
        push    r14
        push    r15
        cmp     qword [cur_fn], -1
        jne     .syntax
        cmp     qword [cur_is_method], 0
        jne     .syntax
        call    next_token
        cmp     qword [tok_kind], 2
        jne     .syntax
        lea     rdi, [fname_buf]
        call    copy_tok_to
        mov     [fname_len], rax
        call    next_token
        lea     rsi, [fname_buf]
        mov     rcx, [fname_len]
        call    fn_find
        cmp     rax, -1
        jne     .redef
        call    parse_params
        mov     r15, 3
        cmp     qword [tok_kind], 3
        jne     .noret
        cmp     qword [tok_sym], 27
        jne     .noret
        call    next_token
        call    resolve_type_tok
        cmp     rax, 3
        je      .typeerr
        mov     r15, rax
        call    next_token
.noret:
        lea     rsi, [fname_buf]
        mov     rcx, [fname_len]
        mov     rdx, [param_n]
        mov     r8, r15
        call    fn_add
        mov     r12, rax
        mov     rax, r12
        shl     rax, 7                  ; id * 16 * 8
        lea     rdi, [fn_args + rax]
        xor     rcx, rcx
.pt:
        cmp     rcx, [param_n]
        jae     .ptdone
        mov     rdx, [param_types + rcx*8]
        mov     [rdi + rcx*8], rdx
        inc     rcx
        jmp     .pt
.ptdone:
        mov     [cur_fn], r12
        mov     qword [cur_is_method], 0
        mov     qword [cur_type], -1
        mov     [cur_ret_type], r15
        mov     qword [loc_count], 0
        mov     qword [frame_slots], 0
        mov     qword [eval_depth], 0
        mov     qword [loop_sp], 0
        call    new_label
        mov     [cur_ret_lbl], rax
        xor     r13, r13
.pl:
        cmp     r13, [param_n]
        jae     .pldone
        mov     rax, r13
        shl     rax, 6
        lea     rsi, [param_names + rax]
        mov     rcx, [param_lens + r13*8]
        mov     rdx, [param_types + r13*8]
        call    local_add
        inc     r13
        jmp     .pl
.pldone:
        mov     rax, [out_base]
        mov     [saved_base], rax
        mov     rax, [out_len]
        mov     [saved_len], rax
        lea     rax, [fn_buf]
        mov     [out_base], rax
        mov     rax, [fn_len]
        mov     [out_len], rax
        mov     rax, r12
        call    emit_fn_label
        mov     rdi, [param_n]
        xor     esi, esi
        call    emit_prologue
        call    parse_block
        call    emit_xor_eax
        mov     rax, [cur_ret_lbl]
        call    emit_label
        call    emit_epilogue
        mov     rax, [out_len]
        mov     [fn_len], rax
        mov     rax, [saved_base]
        mov     [out_base], rax
        mov     rax, [saved_len]
        mov     [out_len], rax
        mov     qword [cur_fn], -1
        mov     qword [cur_is_method], 0
        mov     qword [loc_count], 0
        mov     qword [frame_slots], 0
        mov     qword [eval_depth], 0
        mov     qword [loop_sp], 0
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.syntax:
        lea     rsi, [err_syntax]
        jmp     fail_line
.redef:
        lea     rsi, [err_redef]
        jmp     fail_line
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_method_def: ~ имя(параметры) [-> тип] { тело }
;  r12 = ti (0-based индекс типа)
; ------------------------------------------------------------
parse_method_def:
        push    r12
        push    r13
        push    r14
        push    r15
        call    next_token
        cmp     qword [tok_kind], 2
        jne     .syntax
        lea     rdi, [fname_buf]
        call    copy_tok_to
        mov     [fname_len], rax
        call    next_token
        mov     rax, r12
        add     rax, TY_USER
        lea     rsi, [fname_buf]
        mov     rcx, [fname_len]
        call    method_find
        mov     r14, rax                ; слот или -1
        cmp     r14, -1
        je      .parse_sig
        mov     rcx, r12
        shl     rcx, 5
        add     rcx, r14
        cmp     qword [ty_mown + rcx*8], 0
        jne     .redef
.parse_sig:
        call    parse_params
        cmp     qword [param_n], 5
        ja      .limit
        mov     r15, 3
        cmp     qword [tok_kind], 3
        jne     .noret
        cmp     qword [tok_sym], 27
        jne     .noret
        call    next_token
        call    resolve_type_tok
        cmp     rax, 3
        je      .typeerr
        mov     r15, rax
        call    next_token
.noret:
        cmp     r14, -1
        je      .add_new
        ; переопределение унаследованного метода
        mov     rcx, r12
        shl     rcx, 5
        add     rcx, r14
        mov     rax, [ty_marity + rcx*8]
        cmp     rax, [param_n]
        jne     .typeerr
        mov     rax, [ty_mret + rcx*8]
        cmp     rax, r15
        jne     .typeerr
        mov     r13, [m_count]
        inc     qword [m_count]
        mov     rax, r12
        shl     rax, 5
        add     rax, r14
        mov     [ty_mlabels + rax*8], r13
        mov     qword [ty_mown + rax*8], 1
        jmp     .args_copy
.add_new:
        mov     r13, [m_count]
        inc     qword [m_count]
        mov     rax, r12
        lea     rsi, [fname_buf]
        mov     rcx, [fname_len]
        mov     rdx, [param_n]
        mov     r8, r15
        mov     r9, r13
        call    method_add
        mov     r14, rax
.args_copy:
        mov     rax, r12
        shl     rax, 5
        add     rax, r14
        imul    rax, 40
        lea     rdi, [m_args + rax]
        xor     rcx, rcx
.cp:
        cmp     rcx, [param_n]
        jae     .cpdone
        mov     rdx, [param_types + rcx*8]
        mov     [rdi + rcx*8], rdx
        inc     rcx
        jmp     .cp
.cpdone:
        mov     qword [cur_fn], -1
        mov     qword [cur_is_method], 1
        mov     rax, r12
        add     rax, TY_USER
        mov     [cur_type], rax
        mov     [cur_ret_type], r15
        mov     qword [loc_count], 0
        mov     qword [frame_slots], 1     ; slot 0 = self
        mov     qword [eval_depth], 0
        mov     qword [loop_sp], 0
        call    new_label
        mov     [cur_ret_lbl], rax
        xor     r14, r14
.pl:
        cmp     r14, [param_n]
        jae     .pldone
        mov     rax, r14
        shl     rax, 6
        lea     rsi, [param_names + rax]
        mov     rcx, [param_lens + r14*8]
        mov     rdx, [param_types + r14*8]
        call    local_add
        inc     r14
        jmp     .pl
.pldone:
        mov     rax, [out_base]
        mov     [saved_base], rax
        mov     rax, [out_len]
        mov     [saved_len], rax
        lea     rax, [fn_buf]
        mov     [out_base], rax
        mov     rax, [fn_len]
        mov     [out_len], rax
        mov     rax, r13
        call    emit_m_label
        mov     rdi, [param_n]
        mov     esi, 1
        call    emit_prologue
        call    parse_block
        call    emit_xor_eax
        mov     rax, [cur_ret_lbl]
        call    emit_label
        call    emit_epilogue
        mov     rax, [out_len]
        mov     [fn_len], rax
        mov     rax, [saved_base]
        mov     [out_base], rax
        mov     rax, [saved_len]
        mov     [out_len], rax
        mov     qword [cur_fn], -1
        mov     qword [cur_is_method], 0
        mov     qword [cur_type], -1
        mov     qword [loc_count], 0
        mov     qword [frame_slots], 0
        mov     qword [eval_depth], 0
        mov     qword [loop_sp], 0
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.syntax:
        lea     rsi, [err_syntax]
        jmp     fail_line
.redef:
        lea     rsi, [err_redef]
        jmp     fail_line
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line
.limit:
        lea     rsi, [err_limit]
        jmp     fail_line

; ------------------------------------------------------------
;  type_inherit: r12 = ti (новый), r13 = ti базового класса
;  копирует поля и методы базового класса
; ------------------------------------------------------------
type_inherit:
        push    r12
        push    r13
        push    r14
        push    r15
        push    rbx
        mov     [ty_base + r12*8], r13
        ; --- поля ---
        mov     r15, [ty_nfields + r13*8]
        mov     [ty_nfields + r12*8], r15
        xor     r14, r14
.fc:
        cmp     r14, r15
        jae     .fdone
        mov     rsi, r13
        shl     rsi, 10
        lea     rbx, [ty_fnames]
        add     rsi, rbx
        mov     rdi, r12
        shl     rdi, 10
        lea     rbx, [ty_fnames]
        add     rdi, rbx
        mov     rax, r14
        shl     rax, 5
        add     rsi, rax
        add     rdi, rax
        xor     rcx, rcx
.cn:
        mov     al, [rsi + rcx]
        mov     [rdi + rcx], al
        inc     rcx
        cmp     rcx, 32
        jb      .cn
        mov     rax, r13
        shl     rax, 5
        add     rax, r14
        mov     rdx, [ty_ftypes + rax*8]
        mov     rcx, [ty_foffs + rax*8]
        mov     rax, r12
        shl     rax, 5
        add     rax, r14
        mov     [ty_ftypes + rax*8], rdx
        mov     [ty_foffs + rax*8], rcx
        inc     r14
        jmp     .fc
.fdone:
        ; --- методы ---
        mov     r15, [ty_nmethods + r13*8]
        mov     [ty_nmethods + r12*8], r15
        xor     r14, r14
.mc:
        cmp     r14, r15
        jae     .mdone
        mov     rsi, r13
        shl     rsi, 10
        lea     rbx, [ty_mnames]
        add     rsi, rbx
        mov     rdi, r12
        shl     rdi, 10
        lea     rbx, [ty_mnames]
        add     rdi, rbx
        mov     rax, r14
        shl     rax, 5
        add     rsi, rax
        add     rdi, rax
        xor     rcx, rcx
.mn:
        mov     al, [rsi + rcx]
        mov     [rdi + rcx], al
        inc     rcx
        cmp     rcx, 32
        jb      .mn
        mov     rax, r13
        shl     rax, 5
        add     rax, r14
        mov     r9, rax                 ; индекс метаданных базового
        mov     rdx, [ty_mlabels + rax*8]
        mov     rcx, [ty_marity + rax*8]
        mov     r8, [ty_mret + rax*8]
        mov     rax, r12
        shl     rax, 5
        add     rax, r14
        mov     [ty_mlabels + rax*8], rdx
        mov     [ty_marity + rax*8], rcx
        mov     [ty_mret + rax*8], r8
        mov     qword [ty_mown + rax*8], 0
        mov     rsi, r9
        imul    rsi, 40
        lea     rbx, [m_args]
        add     rsi, rbx
        imul    rax, rax, 40
        lea     rdi, [m_args]
        add     rdi, rax
        xor     rcx, rcx
.ma:
        mov     rdx, [rsi + rcx*8]
        mov     [rdi + rcx*8], rdx
        inc     rcx
        cmp     rcx, 5
        jb      .ma
        inc     r14
        jmp     .mc
.mdone:
        pop     rbx
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret

; ------------------------------------------------------------
;  parse_type_def: & Имя { поля }  |  $ Имя [: Базовый] { поля ~ методы }
; ------------------------------------------------------------
parse_type_def:
        push    r12
        push    r13
        push    r14
        push    r15
        cmp     qword [cur_fn], -1
        jne     .syntax
        cmp     qword [cur_is_method], 0
        jne     .syntax
        xor     r15, r15
        cmp     qword [tok_sym], 26
        jne     .nc
        mov     r15, 1
.nc:
        call    next_token
        cmp     qword [tok_kind], 2
        jne     .syntax
        lea     rdi, [tname_buf]
        call    copy_tok_to
        mov     [tname_len], rax
        call    next_token
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    type_find
        cmp     rax, -1
        jne     .redef
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    type_add
        mov     r12, rax
        sub     r12, TY_USER              ; ti
        mov     rax, r12
        mov     [ty_isclass + rax*8], r15
        ; наследование: $ Dog : Animal
        cmp     qword [tok_kind], 3
        jne     .nobase
        cmp     qword [tok_sym], 4
        jne     .nobase
        test    r15, r15
        jz      .syntax
        call    next_token
        cmp     qword [tok_kind], 2
        jne     .syntax
        mov     rsi, tok_name
        mov     rcx, [tok_nlen]
        call    type_find
        cmp     rax, -1
        je      .undef
        cmp     rax, TY_USER
        jb      .typeerr
        cmp     rax, TY_ARR
        jae     .typeerr
        sub     rax, TY_USER
        mov     r13, rax
        cmp     qword [ty_isclass + r13*8], 0
        je      .typeerr
        call    type_inherit
        call    next_token
.nobase:
        mov     eax, 6
        call    expect_sym
.fields:
        cmp     qword [tok_kind], 3
        jne     .field
        mov     rax, [tok_sym]
        cmp     rax, 7
        je      .close
        cmp     rax, 24
        je      .methods
.field:
        cmp     qword [tok_kind], 2
        jne     .syntax
        lea     rdi, [mem_name]
        call    copy_tok_to
        mov     [mem_nlen], rax
        call    next_token
        cmp     qword [tok_kind], 2
        je      .fieldtypeok
        cmp     qword [tok_kind], 3
        jne     .syntax
        mov     rax, [tok_sym]
        cmp     rax, 28
        je      .fieldtypeok
        cmp     rax, 30
        jne     .syntax
.fieldtypeok:
        call    resolve_type_tok
        cmp     rax, 3
        je      .typeerr
        mov     r13, rax
        mov     rax, r12
        add     rax, TY_USER
        lea     rsi, [mem_name]
        mov     rcx, [mem_nlen]
        call    field_find
        cmp     rax, -1
        jne     .redef
        mov     rax, r12
        lea     rsi, [mem_name]
        mov     rcx, [mem_nlen]
        mov     rdx, r13
        call    field_add
        call    next_token
        cmp     qword [tok_kind], 3
        jne     .syntax
        cmp     qword [tok_sym], 22
        jne     .fields
        call    next_token
        jmp     .fields
.methods:
.mloop:
        cmp     qword [tok_kind], 3
        jne     .syntax
        cmp     qword [tok_sym], 24
        jne     .close
        call    parse_method_def
        jmp     .mloop
.close:
        ; размер объекта: 8*nfields (+8 заголовок vtable для класса)
        mov     rax, [ty_nfields + r12*8]
        shl     rax, 3
        test    r15, r15
        jz      .nosz
        add     rax, 8
.nosz:
        mov     [ty_size + r12*8], rax
        mov     eax, 7
        call    expect_sym
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.syntax:
        lea     rsi, [err_syntax]
        jmp     fail_line
.redef:
        lea     rsi, [err_redef]
        jmp     fail_line
.undef:
        lea     rsi, [err_undef]
        jmp     fail_line
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line
