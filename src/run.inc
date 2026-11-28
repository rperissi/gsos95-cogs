; ================================================================
; GS/OS95: Start > Run takes typing (CoGS fork), XCODE4
; The field of window kind 8 holds what was typed (runbuf). OK or
; Return opens it the way a desktop shortcut is opened (path_open):
; a program starts, a document opens, a folder or a volume gets a window.
;   :Volume:Folder:Name     a full path ('/' may be typed for ':')
;   Volume:Folder:Name      the same, the first ':' left out
;   *:Folder:Name           on the volume GS/OS95 started from
;   Name                    in the root of the start volume, then in its
;                           System folder (the Finder), then a volume of
;                           that name. No search over all drives, and the
;                           volume is looked for here (run_vol), not by
;                           GS/OS: both took far too long to say there is
;                           no such name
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
RUNVS:  .res 2                  ; run_vol: where the volume name starts in runbuf,
RUNVL:  .res 2                  ; its length,
RUNDV:  .res 2                  ; the device asked,
RUNC:   .res 2                  ; characters left to compare
        .popseg

xf_run_draw:
        jsr run_field
        rtl
; ---------- a black desktop while CoGS Web starts and quits ----------
; The Window Manager draws its desktop when a program starts it and when
; the program's window closes. For CoGS.Web that was a second of the
; system's desktop before the first page, and after Quit all the time
; GS/OS95 takes to load again. A desktop message (Message Center type 2,
; format 0 = pattern) makes that black. The message is 42 bytes; the word
; behind the pattern marks it as this one, so the next start of GS/OS95
; takes it out again and no other program gets a black desktop.
CWD_LEN = 42
CWD_SIG = $9595

; before a program is launched (launchbuf): is it CoGS.Web? Then the message
xf_cw_desk:
        ldx launchbuf
        cpx #8
        bcs @n1
@no:    rtl
@n1:    lda launchbuf+2-8,x     ; capitals, '.' comes out as $0E
        and #$DFDF
        cmp #$4F43              ; "CO"
        bne @no
        lda launchbuf+2-6,x
        and #$DFDF
        cmp #$5347              ; "GS"
        bne @no
        lda launchbuf+2-4,x
        and #$DFDF
        cmp #$570E              ; ".W"
        bne @no
        lda launchbuf+2-2,x
        and #$DFDF
        cmp #$4245              ; "EB"
        bne @no
        lda #CWD_LEN
        jsr cwd_new
        bcc @h
        rtl
@h:     lda [LP]                ; the message: all zero is a black pattern
        sta PSRC
        ldy #2
        lda [LP],y
        sta PSRC+2
        ldy #CWD_LEN-2
        lda #CWD_SIG
        sta [PSRC],y
        lda #0
@z:     dey
        dey
        sta [PSRC],y
        bne @z
        pea 1                   ; add
        pea 2                   ; type 2: the desktop
        lda MSGH+2
        pha
        lda MSGH
        pha
        TOOL $1501              ; MessageCenter
        jsr cwd_free
        rtl

; at the start of GS/OS95: the message of xf_cw_desk goes, if it is there
xf_cw_undesk:
        lda #2
        jsr cwd_new
        bcc @h
        rtl
@h:     pea 2                   ; get
        pea 2
        lda MSGH+2
        pha
        lda MSGH
        pha
        TOOL $1501              ; MessageCenter
        bcs @f
        lda [LP]                ; (a shorter message: the word read is not ours)
        sta PSRC
        ldy #2
        lda [LP],y
        sta PSRC+2
        ldy #CWD_LEN-2
        lda [PSRC],y
        cmp #CWD_SIG
        bne @f
        pea 3                   ; delete
        pea 2
        pea 0
        pea 0
        TOOL $1501              ; MessageCenter
@f:     jsr cwd_free
        rtl

; a handle of A bytes -> MSGH and LP. C=1: none
cwd_new:
        sta RUNN
        pha
        pha
        pea $0000
        lda RUNN
        pha
        lda USERID
        pha
        pea $0000               ; not locked: the Message Center sets its size
        pea $0000
        pea $0000
        TOOL $0902              ; NewHandle
        pla
        sta LP
        sta MSGH
        pla
        sta LP+2
        sta MSGH+2
        rts
cwd_free:
        lda MSGH+2
        pha
        lda MSGH
        pha
        TOOL $1002              ; DisposeHandle
        rts

; Start > Programs > Internet > CoGS Web: *:CoGS.Web, as a shortcut to it
xf_cw_start:
        lda #10
        sta boss
        lda #$3A2A              ; "*:"
        sta boss+2
        lda #$6F43              ; "Co"
        sta boss+4
        lda #$5347              ; "GS"
        sta boss+6
        lda #$572E              ; ".W"
        sta boss+8
        lda #$6265              ; "eb"
        sta boss+10
        ldx #boss
        jsr run_try
        bcs @nf
        lda gfi_pb+8
        sta runent
        lda gfi_pb+10
        sta runent+2
        lda #runent
        JSLF xf_path_open
        rtl
@nf:    lda #RUNMSG
        CALL show_msg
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
        ; then "*:System:" + name. boss holds 66 characters
        lda runbuf
        cmp #56
        bcs @typed
        lda #$3A2A              ; "*:"
        sta boss+2
        lda #$7953              ; "Sy"
        sta boss+4
        lda #$7473              ; "st"
        sta boss+6
        lda #$6D65              ; "em"
        sta boss+8
        lda #$003A              ; ":"
        sta boss+10
        ldx #0
@c2:    lda runbuf+2,x
        sta boss+11,x
        inx
        inx
        cpx runbuf
        bcc @c2
        lda runbuf
        clc
        adc #9
        sta boss
        ldx #boss
        jsr run_try
        bcc @open
@typed: lda runbuf+2                ; a path, or perhaps a volume of that name
        and #$00FF
        cmp #'*'
        beq @star
        jsr run_vol                 ; the volume it names has to be there
        bcs @nf
@star:  ldx #runbuf
        jsr run_try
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

; Is the volume that runbuf names there? C=0: yes. It is the first part of
; what was typed, with or without ':' in front. Each device is asked here
; and the 5.25" drives are left out, as My Computer does it. GetFileInfo on
; a volume that is not there has GS/OS go round every device, and an empty
; 5.25" drive takes seconds to say so (12 s for "cogs" on a IIGS with two).
run_vol:
        stz RUNVS
        lda runbuf+2
        and #$00FF
        cmp #':'
        bne @len
        inc RUNVS
@len:   ldx RUNVS
        stz RUNVL
@l:     cpx runbuf
        bcs @got
        lda runbuf+2,x
        and #$00FF
        cmp #':'
        beq @got
        inx
        inc RUNVL
        bra @l
@got:   lda RUNVL
        bne @some
        sec
        rts
@some:  lda #1
        sta RUNDV
@dev:   lda RUNDV
        sta dinfo_pb+2
        lda #$202C              ; DInfo
        ldx #dinfo_pb
        CALL gsos
        bcc @ok
        cmp #$0011              ; no device of that number: the end
        bne @next
        sec
        rts
@ok:    lda dinfo_pb+8          ; a 5.25" drive (block device, removable, ID 0)
        and #$0084
        cmp #$0084
        bne @ask
        lda dinfo_pb+20
        beq @next
@ask:   lda #$2008              ; Volume
        ldx #volume_pb
        CALL gsos
        bcs @next
        ldy #0                  ; the name comes with ':' in front
        lda volname_buf+2
        sta RUNC
        lda volname_buf+4
        and #$00FF
        cmp #':'
        bne @cmp
        iny
        dec RUNC
@cmp:   lda RUNC
        cmp RUNVL
        bne @next
        ldx RUNVS
@c:     lda volname_buf+4,y
        jsr run_up
        sta RUNN
        lda runbuf+2,x
        jsr run_up
        cmp RUNN
        bne @next
        inx
        iny
        dec RUNC
        bne @c
        clc
        rts
@next:  inc RUNDV
        lda RUNDV
        cmp #64
        bcc @dev
@no:    sec
        rts

; the character in A as a capital
run_up: and #$00FF
        cmp #'a'
        bcc @r
        cmp #'z'+1
        bcs @r
        and #$00DF
@r:     rts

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
