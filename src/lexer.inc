; ============================================================
;  lexer.inc - лексер Жара 1.0
;  Токены: 0=EOF 1=NUMBER 2=IDENT 3=SYM 4=STR
;  Символы: 1=<- 2=! 3=? 4=: 5=@ 6={ 7=} 8=( 9=)
;           10=+ 11=- 12=* 13=/ 14=% 15== 16=<> 17=<
;           18=<= 19=> 20=>= 21=. 22=, 23=^ 24=~ 25=& 26=$ 27=->
; ============================================================

; ------------------------------------------------------------
;  next_token: взять текущий токен (из буфера peek или у лексера)
; ------------------------------------------------------------
next_token:
        cmp     qword [pk_valid], 0
        je      lex_raw
        mov     qword [pk_valid], 0
        jmp     lex_raw

; ------------------------------------------------------------
;  peek_token: заглянуть на один токен вперёд
; ------------------------------------------------------------
peek_token:
        mov     rax, [tok_kind]
        mov     [pk_kind], rax
        mov     rax, [tok_sym]
        mov     [pk_sym], rax
        mov     rax, [tok_num]
        mov     [pk_num], rax
        mov     rax, [tok_nlen]
        mov     [pk_nlen], rax
        mov     rax, [tok_str_off]
        mov     [pk_str_off], rax
        mov     rax, [tok_str_len]
        mov     [pk_str_len], rax
        lea     rsi, [tok_name]
        lea     rdi, [pk_name]
        mov     ecx, 64
        rep     movsb
        mov     qword [pk_valid], 1
        jmp     lex_raw

; ------------------------------------------------------------
;  lex_raw: собственно лексер
; ------------------------------------------------------------
lex_raw:
        sub     rsp, 40
.skip:
        mov     rsi, [src_ptr]
        mov     al, [rsi]
        test    al, al
        jz      .eof
        cmp     al, ' '
        je      .adv
        cmp     al, 9
        je      .adv
        cmp     al, 13
        je      .adv
        cmp     al, 10
        je      .nl
        cmp     al, '#'
        je      .comment
        jmp     .token
.adv:
        inc     qword [src_ptr]
        jmp     .skip
.nl:
        inc     qword [line_no]
        inc     qword [src_ptr]
        jmp     .skip
.comment:
        inc     qword [src_ptr]
        mov     rsi, [src_ptr]
        mov     al, [rsi]
        test    al, al
        jz      .eof
        cmp     al, 10
        je      .nl
        jmp     .comment

.token:
        mov     al, [rsi]
        cmp     al, '"'
        je      .string
        cmp     al, '0'
        jb      .maybe_ident
        cmp     al, '9'
        jbe     .number
.maybe_ident:
        mov     dl, al
        cmp     dl, '_'
        je      .ident
        mov     al, dl
        or      al, 32
        cmp     al, 'a'
        jb      .symbols
        cmp     al, 'z'
        ja      .symbols

.ident:
        lea     rdi, [tok_name]
        xor     rcx, rcx
.idloop:
        mov     rsi, [src_ptr]
        mov     dl, [rsi]
        test    dl, dl
        jz      .iddone
        cmp     dl, '_'
        je      .idok
        mov     al, dl
        cmp     al, '0'
        jb      .idalpha
        cmp     al, '9'
        jbe     .idok
.idalpha:
        mov     al, dl
        or      al, 32
        cmp     al, 'a'
        jb      .iddone
        cmp     al, 'z'
        ja      .iddone
.idok:
        cmp     rcx, 31
        jae     .idskip
        mov     [rdi + rcx], dl
        inc     rcx
.idskip:
        inc     qword [src_ptr]
        jmp     .idloop
.iddone:
        mov     byte [rdi + rcx], 0
        mov     [tok_nlen], rcx
        mov     qword [tok_kind], 2
        jmp     .ret

.number:
        xor     rax, rax
.numloop:
        mov     rsi, [src_ptr]
        movzx   rbx, byte [rsi]
        cmp     bl, '0'
        jb      .numdone
        cmp     bl, '9'
        ja      .numdone
        imul    rax, rax, 10
        sub     bl, '0'
        movzx   rbx, bl
        add     rax, rbx
        inc     qword [src_ptr]
        jmp     .numloop
.numdone:
        ; дробная часть: цифры '.' цифра
        mov     rsi, [src_ptr]
        cmp     byte [rsi], '.'
        jne     .numint
        movzx   ebx, byte [rsi + 1]
        cmp     bl, '0'
        jb      .numint
        cmp     bl, '9'
        ja      .numint
        inc     qword [src_ptr]         ; съесть '.'
        xor     rcx, rcx                ; дробное число
        xor     r8, r8                  ; число цифр
.fracloop:
        mov     rsi, [src_ptr]
        movzx   ebx, byte [rsi]
        cmp     bl, '0'
        jb      .fracdone
        cmp     bl, '9'
        ja      .fracdone
        imul    rcx, rcx, 10
        sub     bl, '0'
        movzx   rbx, bl
        add     rcx, rbx
        inc     r8
        inc     qword [src_ptr]
        jmp     .fracloop
.fracdone:
        cvtsi2sd xmm0, rax
        cvtsi2sd xmm1, rcx
        mov     rax, 0x3FF0000000000000 ; 1.0
        movq    xmm2, rax
        mov     r9, 0x4024000000000000  ; 10.0
.scaleloop:
        test    r8, r8
        jz      .scaledone
        movq    xmm3, r9
        mulsd   xmm2, xmm3
        dec     r8
        jmp     .scaleloop
.scaledone:
        divsd   xmm1, xmm2
        addsd   xmm0, xmm1
        movq    rax, xmm0
        mov     [tok_num], rax
        mov     qword [tok_kind], 5
        jmp     .ret
.numint:
        mov     [tok_num], rax
        mov     qword [tok_kind], 1
        jmp     .ret

; ------------------------------------------------------------
;  строковый литерал "..." с экранированием \n \t \r \" \\
; ------------------------------------------------------------
.string:
        inc     qword [src_ptr]         ; пропустить "
        mov     rax, [str_pool_len]
        mov     [tok_str_off], rax
        xor     rcx, rcx                ; длина
.sloop:
        mov     rsi, [src_ptr]
        movzx   eax, byte [rsi]
        test    al, al
        jz      .unterm
        cmp     al, 10
        je      .unterm
        cmp     al, 34
        je      .sdone
        inc     qword [src_ptr]
        cmp     al, 92
        jne     .sput
        mov     rsi, [src_ptr]
        movzx   eax, byte [rsi]
        test    al, al
        jz      .unterm
        cmp     al, 10
        je      .unterm
        inc     qword [src_ptr]
        cmp     al, 'n'
        je      .esc_n
        cmp     al, 't'
        je      .esc_t
        cmp     al, 'r'
        je      .esc_r
        jmp     .sput
.esc_n:
        mov     al, 10
        jmp     .sput
.esc_t:
        mov     al, 9
        jmp     .sput
.esc_r:
        mov     al, 13
.sput:
        mov     rdx, [str_pool_len]
        cmp     rdx, 1048560
        jae     .overflow
        lea     rdi, [str_pool]
        mov     [rdi + rdx], al
        inc     qword [str_pool_len]
        inc     rcx
        jmp     .sloop
.sdone:
        inc     qword [src_ptr]         ; пропустить "
        mov     [tok_str_len], rcx
        mov     qword [tok_kind], 4
        jmp     .ret
.unterm:
        lea     rsi, [err_unterm]
        jmp     fail_line
.overflow:
        lea     rsi, [err_strpool]
        jmp     fail

.symbols:
        mov     rsi, [src_ptr]
        mov     al, [rsi]
        cmp     al, '<'
        je      .lt
        cmp     al, '>'
        je      .gt
        cmp     al, '!'
        je      .s_bang
        cmp     al, '?'
        je      .s_q
        cmp     al, ':'
        je      .s_colon
        cmp     al, '@'
        je      .s_at
        cmp     al, '{'
        je      .s_lb
        cmp     al, '}'
        je      .s_rb
        cmp     al, '('
        je      .s_lp
        cmp     al, ')'
        je      .s_rp
        cmp     al, '+'
        je      .s_plus
        cmp     al, '-'
        je      .s_minus
        cmp     al, '*'
        je      .s_star
        cmp     al, '/'
        je      .s_slash
        cmp     al, '%'
        je      .s_pct
        cmp     al, '='
        je      .s_eq
        cmp     al, '.'
        je      .s_dot
        cmp     al, ','
        je      .s_comma
        cmp     al, '^'
        je      .s_caret
        cmp     al, '~'
        je      .s_tilde
        cmp     al, '&'
        je      .s_amp
        cmp     al, '$'
        je      .s_dollar
        cmp     al, '['
        je      .s_lbr
        cmp     al, ']'
        je      .s_rbr
        jmp     .bad

.lt:
        inc     qword [src_ptr]
        mov     rsi, [src_ptr]
        mov     al, [rsi]
        cmp     al, '-'
        je      .s_assign
        cmp     al, '='
        je      .s_le
        cmp     al, '>'
        je      .s_ne
        cmp     al, '<'
        je      .s_shl
        mov     qword [tok_sym], 17
        jmp     .symdone
.s_shl:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 31
        jmp     .symdone
.s_assign:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 1
        jmp     .symdone
.s_le:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 18
        jmp     .symdone
.s_ne:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 16
        jmp     .symdone

.gt:
        inc     qword [src_ptr]
        mov     rsi, [src_ptr]
        cmp     byte [rsi], '='
        jne     .gt_plain
        inc     qword [src_ptr]
        mov     qword [tok_sym], 20
        jmp     .symdone
.gt_plain:
        cmp     byte [rsi], '>'
        jne     .gt_single
        inc     qword [src_ptr]
        mov     qword [tok_sym], 32
        jmp     .symdone
.gt_single:
        mov     qword [tok_sym], 19
        jmp     .symdone

.s_bang:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 2
        jmp     .symdone
.s_q:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 3
        jmp     .symdone
.s_colon:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 4
        jmp     .symdone
.s_at:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 5
        jmp     .symdone
.s_lb:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 6
        jmp     .symdone
.s_rb:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 7
        jmp     .symdone
.s_lbr:
        inc     qword [src_ptr]
        mov     rsi, [src_ptr]
        cmp     byte [rsi], ']'
        jne     .lbr_single
        inc     qword [src_ptr]
        mov     qword [tok_sym], 30
        jmp     .symdone
.lbr_single:
        mov     qword [tok_sym], 28
        jmp     .symdone
.s_rbr:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 29
        jmp     .symdone
.s_lp:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 8
        jmp     .symdone
.s_rp:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 9
        jmp     .symdone
.s_plus:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 10
        jmp     .symdone
.s_minus:
        inc     qword [src_ptr]
        mov     rsi, [src_ptr]
        cmp     byte [rsi], '>'
        jne     .minus_plain
        inc     qword [src_ptr]
        mov     qword [tok_sym], 27
        jmp     .symdone
.minus_plain:
        mov     qword [tok_sym], 11
        jmp     .symdone
.s_star:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 12
        jmp     .symdone
.s_slash:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 13
        jmp     .symdone
.s_pct:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 14
        jmp     .symdone
.s_eq:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 15
        jmp     .symdone
.s_dot:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 21
        jmp     .symdone
.s_comma:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 22
        jmp     .symdone
.s_caret:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 23
        jmp     .symdone
.s_tilde:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 24
        jmp     .symdone
.s_amp:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 25
        jmp     .symdone
.s_dollar:
        inc     qword [src_ptr]
        mov     qword [tok_sym], 26
        jmp     .symdone

.symdone:
        mov     qword [tok_kind], 3
        jmp     .ret
.eof:
        mov     qword [tok_kind], 0
.ret:
        add     rsp, 40
        ret
.bad:
        lea     rsi, [err_char]
        jmp     fail_line
