; ================================================================
; GS/OS95: Start > Run takes typing (CoGS fork), XCODE4
; The field of window kind 8 holds what was typed (runbuf). OK or
; Return opens it the way a desktop shortcut is opened (path_open):
; a program starts, a document opens, a folder or a volume gets a window.
;   :Volume:Folder:Name     a full path ('/' may be typed for ':')
;   Volume:Folder:Name      the same, the first ':' left out
;   *:Folder:Name           on the volume GS/OS95 started from
;   Name                    in the root of the start volume; if it is not
;                           there, a program of that name on any volume,
;                           root and first folder level (app_find, as
;                           for documents), then a volume of that name
; What was typed stays in the field for the next time. Nothing found:
; message RUNMSG, drawn here (wc_msg has no sprite for it).
; ================================================================
RUNMAX  = 64                    ; longest path a path list entry holds (plist.s)
RUNMSG  = 24                    ; message number after the last of errs (app.s)

        .pushseg
        .segment "BSS"
runbuf: .res 2+RUNMAX           ; what was typed (length word + characters)
runent: .res 4                  ; a path list entry: type, aux type ...
runpath: .res 2+RUNMAX          ; ... and the full path
RUNN:   .res 2
RUNSK:  .res 2
        .popseg

xf_run_draw:
        jsr run_field
        rtl
xf_run_key:
        jsr run_key
        rtl
xf_run_click:
        jsr run_click
        rtl

; the text of message RUNMSG, at the place wc_msg draws its sprites
xf_run_msg:
        lda #rm_de
        ldx LANG
        beq @l
        lda #rm_en
@l:     jsr x4_kb               ; LP2 -> the text in this bank
        ldy #0
@c:     lda [LP2],y
        and #$00FF
        beq @e
        sep #$20
        .a8
        sta boss+2,y            ; drawstr reads the main bank
        rep #$20
        .a16
        iny
        bra @c
@e:     sty STRN
        lda #boss+2
        sta STRP
        lda #WX+40
        sta SX
        lda #WY+34
        sta SY
        lda #BLACK
        CALL setcolor
        CALL drawstr
        rtl
rm_de:  .byte "Datei oder Ordner nicht gefunden.",0
rm_en:  .byte "Cannot find that file or folder.",0

; the field: the end of the text if it is wider than the field, and the caret
run_field:
        lda runbuf              ; nothing sensible in the buffer: empty
        cmp #RUNMAX+1
        bcc @ok
        stz runbuf
@ok:    FILL WX+52,WY+64,WW-68,10,WHITE
        stz RUNSK
@fit:   lda #runbuf+2
        clc
        adc RUNSK
        sta STRP
        lda runbuf
        sec
        sbc RUNSK
        sta STRN
        CALL strwidth
        cmp #WW-78
        bcc @draw
        inc RUNSK
        bra @fit
@draw:  lda #WX+55
        sta SX
        lda #WY+65
        sta SY
        lda #BLACK
        CALL setcolor
        CALL drawstr
        lda SX
        sta RX
        lda #WY+65
        sta RY
        lda #1
        sta RW
        lda #9
        sta RH
        lda #BLACK
        CALL setcolor
        CALL fillrect
        rts

run_key:
        lda KEYC
        cmp #$1B
        bne @k1
        CALL close_win
        rts
@k1:    cmp #$0D
        bne @k2
        jmp run_ok
@k2:    cmp #$7F
        beq @bs
        cmp #$08
        bne @k3
@bs:    lda runbuf
        beq @r
        dec runbuf
        jmp run_field
@k3:    cmp #$20
        bcc @r
        cmp #$7F
        bcs @r
        ldx runbuf
        cpx #RUNMAX
        bcs @r
        sep #$20
        .a8
        sta runbuf+2,x
        rep #$20
        .a16
        inc runbuf
        jmp run_field
@r:     rts

run_click:
        HIT WX+WW-136,WY+WH-26,56,15
        bcc @n
        jmp run_ok
@n:     HIT WX+WW-72,WY+WH-26,62,15
        bcc @r
        CALL close_win
@r:     rts

run_ok: lda runbuf
        bne @go
        CALL close_win          ; nothing typed: as Cancel
        rts
@go:    ; '/' is ':' too, and a ':' at the end goes
        ldx #0
@s:     lda runbuf+2,x
        and #$00FF
        cmp #'/'
        bne @n
        sep #$20
        .a8
        lda #':'
        sta runbuf+2,x
        rep #$20
        .a16
@n:     inx
        cpx runbuf
        bcc @s
        ldx runbuf
        cpx #2
        bcc @bare
        lda runbuf+1,x
        and #$00FF
        cmp #':'
        bne @bare
        dec runbuf
@bare:  ; no ':' and no '*' in it: a program name to look for
        ldx #0
@f:     lda runbuf+2,x
        and #$00FF
        cmp #':'
        beq @typed
        cmp #'*'
        beq @typed
        inx
        cpx runbuf
        bcc @f
        ; "*:" + name first: in the root of the start volume, no search
        lda #$3A2A
        sta boss+2
        ldx #0
@c1:    lda runbuf+2,x
        sta boss+4,x
        inx
        inx
        cpx #RUNMAX
        bcc @c1
        lda runbuf
        inc a
        inc a
        sta boss
        ldx #boss
        jsr run_try
        bcc @open
        ldx #0
@c2:    lda runbuf,x
        sta boss,x
        inx
        inx
        cpx #2+RUNMAX
        bcc @c2
        JSLF xf_app_find
        bcc @typed              ; no program: perhaps a volume of that name
        ldx #launchbuf
        bra @build
@typed: ldx #runbuf
@build: jsr run_try
        bcs @nf
@open:  lda gfi_pb+8
        sta runent
        lda gfi_pb+10
        sta runent+2
        CALL win_pop            ; the Run box goes, then as a shortcut
        lda #runent
        JSLF xf_path_open
        rts
@nf:    lda #RUNMSG             ; not found, the box stays
        CALL show_msg
        rts

; is the GS/OS string at X there? C=0: yes, runpath its full path, gfi_pb its file info
run_try:
        jsr run_path
        bcs @r
        lda #$2006              ; GetFileInfo
        ldx #gfi_pb
        ldy #runpath
        CALL gsosp
@r:     rts

; runpath = the full path for the GS/OS string at X:
; ':...' as it is, '*...' with the start volume for the star, else ':' in front.
; C=1: longer than a path list entry holds
run_path:
        stx TMP
        stz runpath
        lda (TMP)
        sta RUNN
        ldy #2
        lda (TMP),y
        and #$00FF
        cmp #':'
        beq @cp
        cmp #'*'
        bne @rel
        iny
        dec RUNN
        ldx #0
@bv:    cpx bootvol
        bcs @cp
        lda bootvol+2,x
        jsr rp_ch
        inx
        bra @bv
@rel:   lda #':'
        jsr rp_ch
@cp:    lda RUNN
        beq @done
        lda (TMP),y
        jsr rp_ch
        bcs @r
        iny
        dec RUNN
        bra @cp
@done:  clc
@r:     rts

; runpath += character A (X and Y kept). C=1: full
rp_ch:  phx
        ldx runpath
        cpx #RUNMAX
        bcs @full
        sep #$20
        .a8
        sta runpath+2,x
        rep #$20
        .a16
        inc runpath
        plx
        clc
        rts
@full:  plx
        sec
        rts
