; ============================================================
;  expr.inc - выражения, вызовы, доступ к полям/методам/индексам
;  Типы: 0=int 1=bool 2=str 3=void 4=float
;        16..143 = пользовательские типы (ty_index + 16)
;        256..511 = массивы (arr_index + 256)
; ============================================================

; ------------------------------------------------------------
;  check_assign: rax=фактический тип, rcx=ожидаемый
;  при int -> float генерирует преобразование значения в rax
; ------------------------------------------------------------
check_assign:
        cmp     rax, rcx
        je      .ok
        cmp     qword [empty_arr_flag], 0
        je      .noempty
        mov     qword [empty_arr_flag], 0
        cmp     rcx, TY_ARR
        jae     .ok
.noempty:
        cmp     rax, 2
        jae     .notnum
        cmp     rcx, 2
        jb      .ok
        cmp     rcx, TY_FLOAT
        je      .tofloat
        jmp     .bad
.notnum:
        ; int/bool -> float
        cmp     rax, TY_FLOAT
        jne     .notf
        cmp     rcx, 2
        jb      .bad                    ; float -> int/bool неявно нельзя
.notf:
        ; классы: потомок -> предок
        cmp     rax, TY_USER
        jb      .bad
        cmp     rcx, TY_USER
        jb      .bad
        cmp     rax, TY_ARR
        jae     .bad
        cmp     rcx, TY_ARR
        jae     .bad
        sub     rax, TY_USER
        sub     rcx, TY_USER
.walk:
        cmp     rax, rcx
        je      .ok
        cmp     rax, 128
        jae     .bad
        mov     rax, [ty_base + rax*8]
        cmp     rax, -1
        je      .bad
        jmp     .walk
.tofloat:
        sub     rsp, 40
        lea     rsi, [str_seq_itof]
        call    emit_code
        add     rsp, 40
        ret
.ok:
        ret
.bad:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  emit_runtime_call: rdx = строка (блок кода с call)
; ------------------------------------------------------------
emit_runtime_call:
        push    r12
        push    r13
        mov     r12, rdx
        call    emit_align_for_call
        mov     r13, rax
        mov     rsi, r12
        call    emit_code
        test    r13, r13
        jz      .done
        mov     rax, r13
        call    emit_add_rsp
.done:
        pop     r13
        pop     r12
        ret

; ------------------------------------------------------------
;  parse_args: r12 = ожидаемое число аргументов, r13 = указатель на типы (0 = без проверки)
;  текущий токен — '('; результаты аргументов кладутся в стек сгенерированного кода
; ------------------------------------------------------------
parse_args:
        push    r12
        push    r13
        push    r14
        push    r15
        mov     eax, 8
        call    expect_sym
        xor     r14, r14
.loop:
        cmp     qword [tok_kind], 3
        jne     .arg
        cmp     qword [tok_sym], 9
        je      .done
.arg:
        test    r14, r14
        jz      .nocomma
        mov     eax, 22
        call    expect_sym
.nocomma:
        call    parse_expr
        cmp     r14, r12
        jae     .skipcheck
        test    r13, r13
        jz      .skipcheck
        mov     rcx, [r13 + r14*8]
        call    check_assign
.skipcheck:
        call    emit_push_rax
        inc     r14
        jmp     .loop
.done:
        mov     eax, 9
        call    expect_sym
        cmp     r14, r12
        jne     .arity
        mov     rax, r14
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.arity:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  pop_args_fn: rdi = n -> снять со стека аргументы в rdi,rsi,rdx,rcx,r8,r9
; ------------------------------------------------------------
pop_args_fn:
        push    r12
        mov     r12, rdi
.loop:
        test    r12, r12
        jz      .done
        dec     r12
        lea     rcx, [arg_regs]
        mov     rdx, [rcx + r12*8]
        call    emit_pop_reg
        jmp     .loop
.done:
        pop     r12
        ret

; ------------------------------------------------------------
;  pop_args_method: rdi = n -> аргументы в rsi.., затем self в rdi
; ------------------------------------------------------------
pop_args_method:
        push    r12
        mov     r12, rdi
.loop:
        test    r12, r12
        jz      .self
        dec     r12
        lea     rcx, [arg_regs]
        mov     rdx, [rcx + r12*8 + 8]
        call    emit_pop_reg
        jmp     .loop
.self:
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        pop     r12
        ret

; ------------------------------------------------------------
;  parse_call_fn: rax = id функции; текущий токен '('
;  -> rax = тип возврата
; ------------------------------------------------------------
parse_call_fn:
        push    r12
        push    r13
        mov     r12, rax
        push    r12
        mov     rax, [fn_arity + r12*8]
        mov     r12, rax
        mov     rax, [rsp]
        shl     rax, 7                  ; id * 16 * 8
        lea     r13, [fn_args + rax]
        call    parse_args
        mov     rdi, r12
        call    pop_args_fn
        pop     r12
        mov     rax, r12
        xor     edx, edx
        mov     rcx, [fn_arity + r12*8]
        call    emit_call_aligned
        mov     rax, [fn_ret + r12*8]
        pop     r13
        pop     r12
        ret

; ------------------------------------------------------------
;  parse_call_ctor: rax = код типа (>= TY_USER); текущий токен '('
;  объект размещается в куче (rt_alloc), у классов в [rbx] — указатель на vt
; ------------------------------------------------------------
parse_call_ctor:
        push    r12
        push    r13
        push    r14
        push    r15
        mov     r15, rax                ; код типа
        mov     r12, rax
        sub     r12, TY_USER            ; ti
        mov     r14, [ty_nfields + r12*8]
        mov     r12, r14                ; ожидаемое число аргументов
        mov     rax, r15
        sub     rax, TY_USER
        shl     rax, 8                  ; ti * 32 * 8
        lea     r13, [ty_ftypes + rax]
        call    parse_args
        ; выделить память
        mov     rax, r15
        sub     rax, TY_USER
        mov     rax, [ty_size + rax*8]
        lea     rdx, [reg_rdi]
        call    emit_mov_reg_imm
        lea     rdx, [str_call_rt_alloc]
        call    emit_runtime_call
        call    emit_mov_rbx_rax
        ; vtable для класса
        mov     rax, r15
        sub     rax, TY_USER
        cmp     qword [ty_isclass + rax*8], 0
        je      .novt
        call    emit_vt_init
.novt:
        mov     r13, r14
.store:
        test    r13, r13
        jz      .stored
        dec     r13
        call    emit_pop_rcx
        mov     rax, r15
        sub     rax, TY_USER
        shl     rax, 5
        add     rax, r13
        mov     rax, [ty_foffs + rax*8]
        call    emit_field_rbx_rcx
        jmp     .store
.stored:
        lea     rsi, [str_mov_rax_rbx]
        call    emit_code
        mov     rax, r15
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret

; ------------------------------------------------------------
;  emit_setcc: rax = код сравнения 15..20 (целые)
; ------------------------------------------------------------
emit_setcc:
        cmp     rax, 15
        je      .eq
        cmp     rax, 16
        je      .ne
        cmp     rax, 17
        je      .lt
        cmp     rax, 18
        je      .le
        cmp     rax, 19
        je      .gt
        lea     rsi, [str_sge]
        jmp     .emit
.eq:
        lea     rsi, [str_se]
        jmp     .emit
.ne:
        lea     rsi, [str_sne]
        jmp     .emit
.lt:
        lea     rsi, [str_sl]
        jmp     .emit
.le:
        lea     rsi, [str_sle]
        jmp     .emit
.gt:
        lea     rsi, [str_sg]
.emit:
        jmp     emit_code

; ------------------------------------------------------------
;  emit_fsetcc: rax = код сравнения 15..20 (float)
; ------------------------------------------------------------
emit_fsetcc:
        cmp     rax, 15
        je      .eq
        cmp     rax, 16
        je      .ne
        cmp     rax, 17
        je      .lt
        cmp     rax, 18
        je      .le
        cmp     rax, 19
        je      .gt
        lea     rsi, [str_fsge]
        jmp     .emit
.eq:
        lea     rsi, [str_fse]
        jmp     .emit
.ne:
        lea     rsi, [str_fsne]
        jmp     .emit
.lt:
        lea     rsi, [str_fsl]
        jmp     .emit
.le:
        lea     rsi, [str_fsle]
        jmp     .emit
.gt:
        lea     rsi, [str_fsg]
.emit:
        jmp     emit_code

; ------------------------------------------------------------
;  parse_expr -> parse_cmp
; ------------------------------------------------------------
parse_expr:
        mov     qword [empty_arr_flag], 0
        jmp     parse_cmp

; ------------------------------------------------------------
;  parse_cmp: = <> < <= > >=
; ------------------------------------------------------------
parse_cmp:
        push    r12
        push    r13
        push    r14
        push    r15
        call    parse_add
        mov     r12, rax
.loop:
        cmp     qword [tok_kind], 3
        jne     .done
        mov     rax, [tok_sym]
        cmp     rax, 15
        jb      .done
        cmp     rax, 20
        ja      .done
        mov     r13, rax
        call    next_token
        call    emit_push_rax
        call    parse_add
        mov     r14, rax
        ; классификация: r15 = 0 int, 1 float, 2 str, 3 ptr
        xor     r15, r15
        cmp     r12, TY_FLOAT
        je      .fl
        cmp     r14, TY_FLOAT
        je      .fl
        cmp     r12, TY_STR
        je      .chkstr
        cmp     r14, TY_STR
        je      .typeerr
        ; int/bool или указатели (==, <>)
        cmp     r12, 2
        jae     .ptr
        cmp     r14, 2
        jae     .typeerr
        jmp     .have
.ptr:
        cmp     r12, r14
        jne     .typeerr
        cmp     r13, 15
        je      .have
        cmp     r13, 16
        jne     .typeerr
        mov     r15, 3
        jmp     .have
.chkstr:
        cmp     r14, TY_STR
        jne     .typeerr
        mov     r15, 2
        jmp     .have
.fl:
        ; оба должны быть числовыми
        cmp     r12, 2
        jae     .chkf_r
        jmp     .chkf_r2
.chkf_r:
        cmp     r12, TY_FLOAT
        jne     .typeerr
.chkf_r2:
        cmp     r14, 2
        jae     .chkf_r3
        jmp     .fl_ok
.chkf_r3:
        cmp     r14, TY_FLOAT
        jne     .typeerr
.fl_ok:
        mov     r15, 1
.have:
        call    emit_pop_rcx
        call    emit_mov_rbx_rax
        cmp     r15, 1
        je      .do_float
        cmp     r15, 2
        je      .do_str
        ; целые / указатели
        lea     rsi, [str_cmp]
        call    emit_code
        mov     rax, r13
        call    emit_setcc
        jmp     .res
.do_float:
        ; преобразования int -> float
        cmp     r12, TY_FLOAT
        je      .lft
        lea     rsi, [str_itof_rcx]
        call    emit_code
.lft:
        cmp     r14, TY_FLOAT
        je      .rft
        lea     rsi, [str_itof_rbx]
        call    emit_code
.rft:
        lea     rsi, [str_fcmp]
        call    emit_code
        mov     rax, r13
        call    emit_fsetcc
        jmp     .res
.do_str:
        lea     rsi, [str_rt_strcmp]
        call    emit_code
        mov     rax, r13
        call    emit_setcc
.res:
        mov     r12, TY_BOOL
        jmp     .loop
.done:
        mov     rax, r12
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_add: + -
; ------------------------------------------------------------
parse_add:
        push    r12
        push    r13
        push    r14
        push    r15
        call    parse_mul
        mov     r12, rax
.loop:
        cmp     qword [tok_kind], 3
        jne     .done
        mov     rax, [tok_sym]
        cmp     rax, 10
        je      .op
        cmp     rax, 11
        je      .op
        jmp     .done
.op:
        mov     r13, rax
        call    next_token
        call    emit_push_rax
        call    parse_mul
        mov     r14, rax
        ; строки: только +
        cmp     r12, TY_STR
        je      .str_left
        cmp     r14, TY_STR
        je      .typeerr
        ; float?
        cmp     r12, TY_FLOAT
        je      .fl
        cmp     r14, TY_FLOAT
        je      .fl
        ; целые
        cmp     r12, 2
        jae     .typeerr
        cmp     r14, 2
        jae     .typeerr
        call    emit_pop_rcx
        call    emit_mov_rbx_rax
        cmp     r13, 10
        jne     .sub
        lea     rsi, [str_add]
        jmp     .emit_int
.sub:
        lea     rsi, [str_sub]
.emit_int:
        call    emit_code
        lea     rsi, [str_mov_rax_rcx]
        call    emit_code
        mov     r12, TY_INT
        jmp     .loop
.str_left:
        cmp     r14, TY_STR
        jne     .typeerr
        cmp     r13, 10
        jne     .typeerr
        call    emit_pop_rcx
        call    emit_mov_rbx_rax
        lea     rsi, [str_rt_strcat]
        lea     rdx, [str_rt_strcat]
        call    emit_runtime_call
        mov     r12, TY_STR
        jmp     .loop
.fl:
        cmp     r12, 2
        jae     .fl_l
        jmp     .fl_r
.fl_l:
        cmp     r12, TY_FLOAT
        jne     .typeerr
.fl_r:
        cmp     r14, 2
        jae     .fl_r2
        jmp     .fl_ok
.fl_r2:
        cmp     r14, TY_FLOAT
        jne     .typeerr
.fl_ok:
        call    emit_pop_rcx
        call    emit_mov_rbx_rax
        cmp     r12, TY_FLOAT
        je      .fl_l2
        lea     rsi, [str_itof_rcx]
        call    emit_code
.fl_l2:
        cmp     r14, TY_FLOAT
        je      .fl_r3
        lea     rsi, [str_itof_rbx]
        call    emit_code
.fl_r3:
        cmp     r13, 10
        jne     .fsub
        lea     rsi, [str_fadd]
        jmp     .fl_emit
.fsub:
        lea     rsi, [str_fsub]
.fl_emit:
        call    emit_code
        mov     r12, TY_FLOAT
        jmp     .loop
.done:
        mov     rax, r12
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_mul: * / %
; ------------------------------------------------------------
parse_mul:
        push    r12
        push    r13
        push    r14
        push    r15
        call    parse_unary
        mov     r12, rax
.loop:
        cmp     qword [tok_kind], 3
        jne     .done
        mov     rax, [tok_sym]
        cmp     rax, 12
        je      .op
        cmp     rax, 13
        je      .op
        cmp     rax, 14
        je      .op
        jmp     .done
.op:
        mov     r13, rax
        call    next_token
        call    emit_push_rax
        call    parse_unary
        mov     r14, rax
        cmp     r12, TY_FLOAT
        je      .fl
        cmp     r14, TY_FLOAT
        je      .fl
        cmp     r12, 2
        jae     .typeerr
        cmp     r14, 2
        jae     .typeerr
        call    emit_pop_rcx
        call    emit_mov_rbx_rax
        cmp     r13, 12
        je      .mul
        cmp     r13, 13
        je      .div
        ; mod с проверкой деления на ноль
        call    new_label
        mov     r15, rax
        lea     rsi, [str_test_rbx]
        call    emit_code
        mov     rax, r15
        lea     rdx, [str_jnz_pre]
        call    emit_jump_pre
        lea     rdx, [str_call_div0]
        call    emit_runtime_call
        mov     rax, r15
        call    emit_label
        lea     rsi, [str_mod]
        jmp     .emit_int
.mul:
        lea     rsi, [str_imul]
        jmp     .emit_int
.div:
        call    new_label
        mov     r15, rax
        lea     rsi, [str_test_rbx]
        call    emit_code
        mov     rax, r15
        lea     rdx, [str_jnz_pre]
        call    emit_jump_pre
        lea     rdx, [str_call_div0]
        call    emit_runtime_call
        mov     rax, r15
        call    emit_label
        lea     rsi, [str_div]
.emit_int:
        call    emit_code
        mov     r12, TY_INT
        jmp     .loop
.fl:
        cmp     r13, 14
        je      .typeerr
        cmp     r12, 2
        jae     .fl_l
        jmp     .fl_r
.fl_l:
        cmp     r12, TY_FLOAT
        jne     .typeerr
.fl_r:
        cmp     r14, 2
        jae     .fl_r2
        jmp     .fl_ok
.fl_r2:
        cmp     r14, TY_FLOAT
        jne     .typeerr
.fl_ok:
        call    emit_pop_rcx
        call    emit_mov_rbx_rax
        cmp     r12, TY_FLOAT
        je      .fl_l2
        lea     rsi, [str_itof_rcx]
        call    emit_code
.fl_l2:
        cmp     r14, TY_FLOAT
        je      .fl_r3
        lea     rsi, [str_itof_rbx]
        call    emit_code
.fl_r3:
        cmp     r13, 12
        jne     .fdiv
        lea     rsi, [str_fmul]
        jmp     .fl_emit
.fdiv:
        lea     rsi, [str_fdiv]
.fl_emit:
        call    emit_code
        mov     r12, TY_FLOAT
        jmp     .loop
.done:
        mov     rax, r12
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_unary: -
; ------------------------------------------------------------
parse_unary:
        cmp     qword [tok_kind], 3
        jne     parse_primary
        cmp     qword [tok_sym], 11
        jne     parse_primary
        call    next_token
        call    parse_unary
        cmp     rax, TY_FLOAT
        je      .flt
        cmp     rax, 2
        jae     .typeerr
        lea     rsi, [str_neg]
        call    emit_code
        xor     eax, eax
        ret
.flt:
        lea     rsi, [str_fneg]
        call    emit_code
        mov     eax, TY_FLOAT
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_index_read: r14 = тип контейнера (str или массив), значение в rax
;  текущий токен '[' -> съедает [индекс], кладёт элемент в rax, возвращает тип
; ------------------------------------------------------------
parse_index_read:
        push    r12
        push    r13
        mov     eax, 28
        call    expect_sym
        call    emit_push_rax           ; контейнер
        call    parse_expr
        cmp     rax, 2
        jae     .typeerr
        mov     eax, 29
        call    expect_sym
        cmp     r14, TY_STR
        je      .str
        cmp     r14, TY_ARR
        jb      .typeerr
        mov     rax, r14
        call    array_elem
        mov     r13, rax                ; тип элемента
        lea     rsi, [str_mov_rsi_rax_s]
        call    emit_code
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        lea     rdx, [str_call_arr_get]
        call    emit_runtime_call
        mov     rax, r13
        pop     r13
        pop     r12
        ret
.str:
        mov     r13, TY_INT
        lea     rsi, [str_mov_rsi_rax_s]
        call    emit_code
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        lea     rdx, [str_call_str_get]
        call    emit_runtime_call
        mov     rax, TY_INT
        pop     r13
        pop     r12
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line

; ------------------------------------------------------------
;  parse_primary + постфиксные .поле / .метод(...) / [индекс]
; ------------------------------------------------------------
parse_primary:
        push    r12
        push    r13
        push    r14
        push    r15
        cmp     qword [tok_kind], 1
        je      .num
        cmp     qword [tok_kind], 5
        je      .flt
        cmp     qword [tok_kind], 4
        je      .str
        cmp     qword [tok_kind], 2
        je      .ident
        cmp     qword [tok_kind], 3
        jne     .syntax
        mov     rax, [tok_sym]
        cmp     rax, 8
        je      .paren
        cmp     rax, 28
        je      .arrlit
        cmp     rax, 30
        je      .emptyarr
        jmp     .syntax

.paren:
        call    next_token
        call    parse_expr
        mov     r14, rax
        mov     eax, 9
        call    expect_sym
        jmp     .postfix

.num:
        mov     rax, [tok_num]
        call    emit_mov_rax_imm
        call    next_token
        mov     r14, TY_INT
        jmp     .postfix

.flt:
        mov     rax, [tok_num]
        call    emit_mov_rax_imm
        call    next_token
        mov     r14, TY_FLOAT
        jmp     .postfix

.str:
        mov     rax, [str_count]
        cmp     rax, 16384
        jae     .strlimit
        mov     rcx, [tok_str_off]
        mov     [str_offs + rax*8], rcx
        mov     rcx, [tok_str_len]
        mov     [str_lens + rax*8], rcx
        inc     qword [str_count]
        call    emit_lea_str_rax
        call    next_token
        mov     r14, TY_STR
        jmp     .postfix

.emptyarr:
        call    next_token
        xor     eax, eax
        lea     rdx, [reg_rdi]
        call    emit_mov_reg_imm
        lea     rdx, [str_call_arr_new]
        call    emit_runtime_call
        mov     rdi, TY_INT
        call    array_type_get
        mov     r14, rax
        mov     qword [empty_arr_flag], 1
        jmp     .postfix

.arrlit:
        call    next_token               ; съесть '['
        xor     r12, r12                 ; счётчик
        mov     r13, TY_INT              ; тип элемента
.arrloop:
        cmp     qword [tok_kind], 3
        jne     .arritem
        cmp     qword [tok_sym], 29
        je      .arrdone
.arritem:
        test    r12, r12
        jz      .arrnocomma
        mov     eax, 22
        call    expect_sym
.arrnocomma:
        call    parse_expr
        mov     r15, [empty_arr_flag]
        mov     qword [empty_arr_flag], 0
        test    r12, r12
        jnz     .arrcheck
        test    r15, r15
        jz      .arrfirst
        mov     r13, -2
        jmp     .arrpush
.arrfirst:
        mov     r13, rax
        jmp     .arrpush
.arrcheck:
        cmp     r13, -2
        jne     .arrhave
        test    r15, r15
        jnz     .arrpush
        mov     r13, rax
        jmp     .arrpush
.arrhave:
        test    r15, r15
        jnz     .arrpush
        push    rax
        mov     rcx, r13
        call    common_class_type
        cmp     rax, -1
        je      .arrnotcls
        mov     r13, rax
        pop     rax
        jmp     .arrpush
.arrnotcls:
        pop     rax
        mov     rcx, r13
        call    check_assign
.arrpush:
        call    emit_push_rax
        inc     r12
        jmp     .arrloop
.arrdone:
        mov     eax, 29
        call    expect_sym
        cmp     r13, -2
        jne     .arrtypeok
        mov     rdi, TY_INT
        call    array_type_get
        mov     r13, rax
.arrtypeok:
        mov     rax, r12
        lea     rdx, [reg_rdi]
        call    emit_mov_reg_imm
        lea     rdx, [str_call_arr_new]
        call    emit_runtime_call
        call    emit_mov_rbx_rax
        mov     r15, r12
.arrfill:
        test    r15, r15
        jz      .arrfilled
        dec     r15
        lea     rdx, [reg_rdx]
        call    emit_pop_reg
        lea     rsi, [str_mov_rdi_rbx_s]
        call    emit_code
        mov     rax, r15
        lea     rdx, [reg_rsi]
        call    emit_mov_reg_imm
        lea     rdx, [str_call_arr_set]
        call    emit_runtime_call
        jmp     .arrfill
.arrfilled:
        lea     rsi, [str_mov_rax_rbx]
        call    emit_code
        mov     rdi, r13
        call    array_type_get
        mov     r14, rax
        jmp     .postfix

.ident:
        lea     rdi, [tname_buf]
        call    copy_tok_to
        mov     [tname_len], rax
        call    next_token
        ; литералы true / false
        lea     rdi, [str_kw_true]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .lit_true
        lea     rdi, [str_kw_false]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .lit_false
        ; self?
        cmp     qword [cur_is_method], 0
        je      .not_self
        lea     rdi, [str_self]
        lea     rsi, [tname_buf]
        mov     ecx, 4
        call    name_match
        test    rax, rax
        jnz     .self
        lea     rdi, [str_super]
        lea     rsi, [tname_buf]
        mov     ecx, 5
        call    name_match
        test    rax, rax
        jnz     .super
.not_self:
        ; локальная переменная?
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    local_find
        cmp     rax, -1
        je      .try_field
        mov     r13, rax
        mov     rax, [loc_slots + r13*8]
        call    emit_slot_load_rax
        mov     r14, [loc_types + r13*8]
        jmp     .postfix
.lit_true:
        mov     rax, 1
        call    emit_mov_rax_imm
        mov     r14, TY_BOOL
        jmp     .postfix
.lit_false:
        xor     eax, eax
        call    emit_mov_rax_imm
        mov     r14, TY_BOOL
        jmp     .postfix
.self:
        xor     eax, eax
        call    emit_slot_load_rax
        mov     r14, [cur_type]
        jmp     .postfix
.super:
        ; super.метод(аргументы) — прямой вызов метода базового класса
        mov     eax, 21
        call    expect_sym
        cmp     qword [tok_kind], 2
        jne     .syntax
        lea     rdi, [mem_name]
        call    copy_tok_to
        mov     [mem_nlen], rax
        call    next_token
        mov     rax, [cur_type]
        sub     rax, TY_USER
        mov     rax, [ty_base + rax*8]
        cmp     rax, -1
        je      .undef
        mov     r13, rax                ; ti базового класса
        add     rax, TY_USER
        lea     rsi, [mem_name]
        mov     rcx, [mem_nlen]
        call    method_find
        cmp     rax, -1
        je      .undef
        mov     r15, rax                ; слот
        mov     rax, r13
        shl     rax, 5
        add     rax, r15
        mov     r12, [ty_mlabels + rax*8]
        mov     r14, [ty_mret + rax*8]
        mov     rax, [ty_marity + rax*8]
        push    r14
        push    r12
        push    rax
        xor     eax, eax
        call    emit_slot_load_rax      ; self
        call    emit_push_rax
        mov     rax, r13
        shl     rax, 5
        add     rax, r15
        imul    rax, 40
        lea     r13, [m_args + rax]
        mov     r12, [rsp]              ; arity
        call    parse_args
        pop     rdi                     ; arity
        mov     r13, rdi
        call    pop_args_method
        pop     r12                     ; label id
        pop     r14                     ; тип возврата
        mov     rax, r12
        mov     edx, 1
        lea     rcx, [r13 + 1]
        call    emit_call_aligned
        jmp     .postfix
.try_field:
        cmp     qword [cur_is_method], 0
        je      .try_global
        mov     rax, [cur_type]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    field_find
        cmp     rax, -1
        je      .try_global
        mov     r13, rax                ; индекс поля
        xor     eax, eax
        call    emit_slot_load_rax      ; self
        mov     rax, [cur_type]
        sub     rax, TY_USER
        shl     rax, 5
        add     rax, r13
        mov     rdx, [ty_foffs + rax*8]
        mov     rcx, [ty_ftypes + rax*8]
        push    rcx
        mov     rax, rdx
        call    emit_field_rax
        pop     r14
        jmp     .postfix
.try_global:
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    global_find
        cmp     rax, -1
        je      .try_builtin
        mov     r13, rax
        call    emit_load_var
        mov     r14, [g_types + r13*8]
        jmp     .postfix
.try_builtin:
        call    parse_builtin
        cmp     rax, -1
        je      .try_ctor
        mov     r14, rax
        jmp     .postfix
.try_ctor:
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    type_find
        cmp     rax, -1
        je      .try_fn
        cmp     rax, TY_USER
        jb      .undef
        mov     r12, rax
        cmp     qword [tok_kind], 3
        jne     .syntax
        cmp     qword [tok_sym], 8
        jne     .syntax
        mov     rax, r12
        call    parse_call_ctor
        mov     r14, rax
        jmp     .postfix
.try_fn:
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    fn_find
        cmp     rax, -1
        je      .undef
        mov     r12, rax
        cmp     qword [tok_kind], 3
        jne     .syntax
        cmp     qword [tok_sym], 8
        jne     .syntax
        mov     rax, r12
        call    parse_call_fn
        mov     r14, rax
        jmp     .postfix

; ---- постфикс: .поле, .метод(...), [индекс] ----
.postfix:
        cmp     qword [tok_kind], 3
        jne     .done
        mov     rax, [tok_sym]
        cmp     rax, 28
        je      .index
        cmp     rax, 21
        jne     .done
        call    next_token               ; съесть '.'
        cmp     qword [tok_kind], 2
        jne     .syntax
        lea     rdi, [mem_name]
        call    copy_tok_to
        mov     [mem_nlen], rax
        call    next_token
        ; метод?
        cmp     qword [tok_kind], 3
        jne     .field
        cmp     qword [tok_sym], 8
        je      .method
.field:
        cmp     r14, TY_USER
        jb      .typeerr
        cmp     r14, TY_ARR
        jae     .typeerr
        mov     rax, r14
        lea     rsi, [mem_name]
        mov     rcx, [mem_nlen]
        call    field_find
        cmp     rax, -1
        je      .undef
        mov     r15, rax
        mov     rax, r14
        sub     rax, TY_USER
        shl     rax, 5
        add     rax, r15
        mov     rdx, [ty_foffs + rax*8]
        mov     rcx, [ty_ftypes + rax*8]
        push    rcx
        mov     rax, rdx
        call    emit_field_rax
        pop     r14
        jmp     .postfix
.method:
        cmp     r14, TY_USER
        jb      .typeerr
        cmp     r14, TY_ARR
        jae     .typeerr
        mov     rax, r14
        lea     rsi, [mem_name]
        mov     rcx, [mem_nlen]
        call    method_find
        cmp     rax, -1
        je      .undef
        mov     r15, rax                ; слот
        mov     rcx, r14
        sub     rcx, TY_USER
        shl     rcx, 5
        add     rcx, r15
        mov     r12, [ty_mlabels + rcx*8] ; label id
        mov     [m_label_tmp], r12
        mov     rax, [ty_marity + rcx*8]
        mov     [m_arity_tmp], rax
        push    rcx                     ; индекс метаданных
        call    emit_push_rax           ; self в стек
        pop     rcx
        push    rcx
        imul    rax, rcx, 40
        lea     r13, [m_args + rax]
        mov     r12, [m_arity_tmp]
        call    parse_args
        pop     rcx
        push    rcx
        mov     rdi, [m_arity_tmp]
        call    pop_args_method
        pop     rcx
        push    rcx
        ; r12 = label id, r15 = слот, r14 = тип
        mov     rax, r14
        sub     rax, TY_USER
        cmp     qword [ty_isclass + rax*8], 0
        je      .mstatic
        call    emit_load_vtable_rdi
        mov     rax, r15
        mov     rdx, [m_arity_tmp]
        inc     rdx
        call    emit_call_virtual
        jmp     .mret
.mstatic:
        mov     rax, [m_label_tmp]
        mov     edx, 1
        mov     rcx, [m_arity_tmp]
        inc     rcx
        call    emit_call_aligned
.mret:
        pop     rax
        mov     r14, [ty_mret + rax*8]
        jmp     .postfix
.index:
        mov     rax, r14
        call    parse_index_read
        mov     r14, rax
        jmp     .postfix

.done:
        mov     rax, r14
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
.strlimit:
        lea     rsi, [err_vars]
        jmp     fail

; ============================================================
;  parse_builtin: встроенные функции
;  имя в tname_buf/tname_len, текущий токен '('
;  -> rax = тип результата, или -1 если имя не встроенное
; ============================================================
parse_builtin:
        push    r12
        push    r13
        push    r14
        push    r15
        cmp     qword [tok_kind], 3
        jne     .notfound
        cmp     qword [tok_sym], 8
        jne     .notfound
        lea     rdi, [str_b_len]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_len
        lea     rdi, [str_b_push]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_push
        lea     rdi, [str_b_pop]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_pop
        lea     rdi, [str_b_arr]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_arr
        lea     rdi, [str_b_input]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_input
        lea     rdi, [str_b_input_int]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_input_int
        lea     rdi, [str_b_input_float]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_input_float
        lea     rdi, [str_b_print]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_print
        lea     rdi, [str_b_str]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_str
        lea     rdi, [str_b_int]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_int
        lea     rdi, [str_b_float]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_float
        lea     rdi, [str_b_substr]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_substr
        lea     rdi, [str_b_find]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_find
        lea     rdi, [str_b_exit]
        lea     rsi, [tname_buf]
        mov     rcx, [tname_len]
        call    name_match
        test    rax, rax
        jnz     .b_exit
        jmp     .notfound

.b_len:
        call    next_token
        call    parse_expr
        mov     r14, rax
        mov     eax, 9
        call    expect_sym
        cmp     r14, TY_STR
        je      .len_str
        cmp     r14, TY_ARR
        jb      .typeerr
        lea     rsi, [str_load_len_rax]
        call    emit_code
        jmp     .ret_int
.len_str:
        lea     rdx, [str_seq_strlen]
        call    emit_runtime_call
        jmp     .ret_int

.b_push:
        call    next_token
        call    parse_expr
        mov     r14, rax
        cmp     r14, TY_ARR
        jb      .typeerr
        push    r14                     ; тип массива
        call    emit_push_rax
        mov     eax, 22
        call    expect_sym
        mov     rax, r14
        call    array_elem
        mov     r15, rax
        call    parse_expr
        mov     r14, rax
        mov     eax, 9
        call    expect_sym
        mov     rax, r14
        mov     rcx, r15
        call    check_assign
        lea     rsi, [str_mov_rsi_rax_s]
        call    emit_code
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        lea     rdx, [str_call_arr_push]
        call    emit_runtime_call
        pop     rax
        jmp     .out

.b_pop:
        call    next_token
        call    parse_expr
        mov     r14, rax
        cmp     r14, TY_ARR
        jb      .typeerr
        mov     eax, 9
        call    expect_sym
        lea     rsi, [str_mov_rdi_rax_s]
        call    emit_code
        lea     rdx, [str_call_arr_pop]
        call    emit_runtime_call
        mov     rax, r14
        call    array_elem
        jmp     .out

.b_arr:
        call    next_token
        call    parse_expr
        cmp     rax, 2
        jae     .typeerr
        mov     eax, 9
        call    expect_sym
        lea     rsi, [str_mov_rdi_rax_s]
        call    emit_code
        lea     rdx, [str_call_arr_new]
        call    emit_runtime_call
        mov     rdi, TY_INT
        call    array_type_get
        jmp     .out

.b_input:
        call    next_token
        mov     eax, 9
        call    expect_sym
        lea     rdx, [str_call_read_line]
        call    emit_runtime_call
        mov     rax, TY_STR
        jmp     .out

.b_input_int:
        call    next_token
        mov     eax, 9
        call    expect_sym
        lea     rdx, [str_seq_read_atoi]
        call    emit_runtime_call
        jmp     .ret_int

.b_input_float:
        call    next_token
        mov     eax, 9
        call    expect_sym
        lea     rdx, [str_seq_read_atof]
        call    emit_runtime_call
        mov     rax, TY_FLOAT
        jmp     .out

.b_print:
        call    next_token
        call    parse_expr
        mov     r14, rax
        mov     eax, 9
        call    expect_sym
        cmp     r14, TY_STR
        je      .pr_str
        cmp     r14, TY_FLOAT
        je      .pr_flt
        cmp     r14, TY_ARR
        jae     .pr_arr
        cmp     r14, 2
        jae     .typeerr
        lea     rdx, [str_call_put_int]
        call    emit_runtime_call
        jmp     .ret_void
.pr_flt:
        lea     rdx, [str_call_put_float]
        call    emit_runtime_call
        jmp     .ret_void
.pr_str:
        lea     rdx, [str_call_put_str]
        call    emit_runtime_call
        jmp     .ret_void
.pr_arr:
        call    emit_push_rax
        mov     rax, r14
        call    arr_kind_code
        mov     r15, rax
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        mov     rax, r15
        lea     rdx, [reg_rsi]
        call    emit_mov_reg_imm
        lea     rdx, [str_call_print_arr]
        call    emit_runtime_call
        jmp     .ret_void

.b_str:
        call    next_token
        call    parse_expr
        mov     r14, rax
        mov     eax, 9
        call    expect_sym
        cmp     r14, TY_STR
        je      .ret_str
        cmp     r14, TY_FLOAT
        je      .cv_f2s
        cmp     r14, 2
        jae     .typeerr
        lea     rdx, [str_seq_itoa]
        call    emit_runtime_call
        jmp     .ret_str
.cv_f2s:
        lea     rdx, [str_seq_ftoa]
        call    emit_runtime_call
        jmp     .ret_str

.b_int:
        call    next_token
        call    parse_expr
        mov     r14, rax
        mov     eax, 9
        call    expect_sym
        cmp     r14, TY_FLOAT
        je      .cv_f2i
        cmp     r14, TY_STR
        je      .cv_s2i
        jmp     .ret_int
.cv_f2i:
        lea     rsi, [str_seq_ftoi]
        call    emit_code
        jmp     .ret_int
.cv_s2i:
        lea     rdx, [str_seq_atoi]
        call    emit_runtime_call
        jmp     .ret_int

.b_float:
        call    next_token
        call    parse_expr
        mov     r14, rax
        mov     eax, 9
        call    expect_sym
        cmp     r14, TY_FLOAT
        je      .ret_float
        cmp     r14, TY_STR
        je      .cv_s2f
        cmp     r14, 2
        jae     .typeerr
        lea     rsi, [str_seq_itof]
        call    emit_code
        jmp     .ret_float
.cv_s2f:
        lea     rdx, [str_seq_atof]
        call    emit_runtime_call
        jmp     .ret_float

.b_substr:
        call    next_token
        call    parse_expr
        cmp     rax, TY_STR
        jne     .typeerr
        call    emit_push_rax
        mov     eax, 22
        call    expect_sym
        call    parse_expr
        cmp     rax, 2
        jae     .typeerr
        call    emit_push_rax
        mov     eax, 22
        call    expect_sym
        call    parse_expr
        cmp     rax, 2
        jae     .typeerr
        call    emit_push_rax
        mov     eax, 9
        call    expect_sym
        lea     rdx, [reg_rdx]
        call    emit_pop_reg
        lea     rdx, [reg_rsi]
        call    emit_pop_reg
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        lea     rdx, [str_call_substr]
        call    emit_runtime_call
        jmp     .ret_str

.b_find:
        call    next_token
        call    parse_expr
        cmp     rax, TY_STR
        jne     .typeerr
        call    emit_push_rax
        mov     eax, 22
        call    expect_sym
        call    parse_expr
        cmp     rax, TY_STR
        jne     .typeerr
        call    emit_push_rax
        mov     eax, 9
        call    expect_sym
        lea     rdx, [reg_rsi]
        call    emit_pop_reg
        lea     rdx, [reg_rdi]
        call    emit_pop_reg
        lea     rdx, [str_call_find]
        call    emit_runtime_call
        jmp     .ret_int

.b_exit:
        call    next_token
        call    parse_expr
        cmp     rax, 2
        jae     .typeerr
        mov     eax, 9
        call    expect_sym
        lea     rsi, [str_mov_rdi_rax_s]
        call    emit_code
        lea     rdx, [str_call_rt_exit]
        call    emit_runtime_call
        jmp     .ret_void

.ret_int:
        mov     rax, TY_INT
        jmp     .out
.ret_float:
        mov     rax, TY_FLOAT
        jmp     .out
.ret_str:
        mov     rax, TY_STR
        jmp     .out
.ret_void:
        mov     rax, TY_VOID
.out:
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.notfound:
        mov     rax, -1
        pop     r15
        pop     r14
        pop     r13
        pop     r12
        ret
.typeerr:
        lea     rsi, [err_type]
        jmp     fail_line
