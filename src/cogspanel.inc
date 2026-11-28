; ================================================================
; GS/OS95 CoGS fork: the CoGS card's panel (window kind 29), XCODE4
; Start > Settings > CoGS. Five pages in the look of a 95 property sheet:
;   Status  the card, its network and its addresses
;   Wi-Fi   the networks the card sees; pick one, type the password, Connect
;           (WIFI_JOIN, then WIFI_SAVE so the card keeps it)
;   Drives  the card's mount table, one row per drive (read only)
;   Clock   the card's clock next to the IIgs clock, and "Set clock"
;   Tools   the MS-DOS prompt's network commands (ping, trace, DNS lookup,
;           port check, public address, connection test) with a host field
; The card is asked when a page opens and on Refresh, never while drawing.
; Its answers are kept in the network buffer bank at $F000-$F5FF (the
; Uthernet's UDP buffer, not used with a CoGS card), so the main bank only
; holds the few words below.
; ================================================================
PNKIND  = 29
PN_W    = 240
PN_H    = 170

; in the buffer bank
PN_INFO = $F000                 ; NETINFO reply (up to 96 bytes)
PN_STAT = $F060                 ; STATUS reply (9)
PN_PING = $F070                 ; PING reply (4)
PN_TIME = $F078                 ; LOCALTIME reply (6)
PN_RES  = $F07E                 ; result of WIFI_JOIN / WIFI_SAVE
PN_PSK  = $F080                 ; the password: length, characters (63)
PN_REQ  = $F0C0                 ; payload of WIFI_JOIN / WIFI_SAVE (up to 97)
PN_DATA = $F130                 ; the page's list: the scan reply, or the drives
PN_DMAX = $F5C0-PN_DATA
PN_DREC = 146                   ; one drive: result, unit, length, the URL's first 143
PN_HOST = $F5C0                 ; Tools: the host as typed: length, characters (63)
PN_TLW  = 56                    ; Tools: one line of the result: length, characters (55)
PN_TLN  = 20                    ; lines kept
PN_TVIS = 7                     ; lines in the result box
PN_TPIX = 198                   ; widest line in the box, in dots
PN_NTAB = 5
PN_CCLK = PN_DATA               ; clock page: year (2), month, day, hour, minute, second
PN_GCLK = PN_DATA+8
PN_VIS  = 6                     ; rows in the Wi-Fi list

        .pushseg
        .segment "BSS"
PNTAB:  .res 2                  ; page 0..4
PNCAP:  .res 2                  ; 1: a tool runs, x4_put sends its text to pn_out
PNTOOL: .res 2                  ; the tool Return and Run start
PNOPEN: .res 2                  ; the result's last line is still being written
PNCARD: .res 2                  ; 0 the card is there, 1 none, 2 the network runs on another card
PNVAL:  .res 2                  ; the page's answers are in the buffer
PNN:    .res 2                  ; rows in the list
PNSEL:  .res 2
PNTOP:  .res 2
PNMSG:  .res 2                  ; line at the bottom of the page (pn_msgs)
PNSHOW: .res 2                  ; password as typed
PNI:    .res 2
PNJ:    .res 2
PNK:    .res 2
PNP:    .res 2
PNQ:    .res 2
PNC:    .res 2
PNX:    .res 2
PNY:    .res 2
PNW:    .res 2
PNHT:    .res 2
        .popseg

.macro PSTR lbl, a1, a2, a3, a4, a5
lbl:    .byte .ident(.concat(.string(lbl), "_z")) - lbl - 1
        .byte a1
  .ifnblank a2
        .byte a2
  .endif
  .ifnblank a3
        .byte a3
  .endif
  .ifnblank a4
        .byte a4
  .endif
  .ifnblank a5
        .byte a5
  .endif
.ident(.concat(.string(lbl), "_z")):
.endmacro
; text lbl / lbl_en at xx,yy in black
.macro PTX xx, yy, lbl
        lda #xx
        sta SX
        lda #yy
        sta SY
        lda #lbl
        ldx #.ident(.concat(.string(lbl), "_en"))
        jsr pn_tx
.endmacro
; label of row n on the Status page, then the value column
.macro PROW n, lbl
        lda #WX+12
        sta SX
        lda #WY+35+n*10
        sta SY
        lda #lbl
        ldx #.ident(.concat(.string(lbl), "_en"))
        jsr pn_tx
        jsr pn_val
.endmacro
.macro PFILL xx, yy, ww, hh, cc
        RECT xx,yy,ww,hh
        lda #cc
        jsr pn_fill
.endmacro

; ---------- small helpers ----------
; byte at Y in the buffer bank -> A
pn_rd:  lda NWB
        sta PSRC+2
        stz PSRC
        lda [PSRC],y
        and #$00FF
        rts
; byte A to Y in the buffer bank, Y one further
pn_wr:  pha
        lda NWB
        sta PSRC+2
        stz PSRC
        pla
        sep #$20
        sta [PSRC],y
        rep #$20
        iny
        rts
pn_fill:
        CALL setcolor
        CALL fillrect
        rts
pn_r:   lda PNX
        sta RX
        lda PNY
        sta RY
        lda PNW
        sta RW
        lda PNHT
        sta RH
        rts
pn_tx:  pha
        phx
        lda #BLACK
        CALL setcolor
        jsr cb_clr
        plx
        pla
        jsr cb_sl
        jmp cb_draw
pn_val: lda #WX+92
        sta SX
        jmp cb_clr
; A as two hex digits
pn_hex: pha
        lsr
        lsr
        lsr
        lsr
        jsr @d
        pla
@d:     and #$000F
        cmp #10
        bcc @n
        adc #6
@n:     adc #'0'
        jmp cb_ch
; the four bytes at Y in the buffer bank as an address
pn_ip:  sty PNP
        stz PNQ
@l:     ldy PNP
        jsr pn_rd
        ldx #1
        jsr cb_num
        inc PNP
        inc PNQ
        lda PNQ
        cmp #4
        bcs @r
        lda #'.'
        jsr cb_ch
        bra @l
@r:     rts
; the network name of NETINFO, at most 26 characters. C=1: there is none
pn_ssid:
        ldy #PN_INFO+28
        jsr pn_rd
        bne @h
        sec
        rts
@h:     cmp #27
        bcc *+5
        lda #26
        sta PNQ
        ldy #PN_INFO+29
; PNQ characters from Y in the buffer bank
pn_chars:
        sty PNP
@l:     lda PNQ
        beq @r
        ldy PNP
        jsr pn_rd
        cmp #$20
        bcc @q
        cmp #$7F
        bcc @c
@q:     lda #'?'
@c:     jsr cb_ch
        inc PNP
        dec PNQ
        bra @l
@r:     clc
        rts

; ---------- the card ----------
; the usual wait (5 s for each byte), nothing sent after the command
pn_std: lda #300
        sta CXTMO
        stz CXRAW
        rts
; command A with X bytes from CXPRE; the reply's first CXDMAX bytes go to Y
; in the buffer bank. C=1: no reply (NERR, CXERR as cg_tool leaves them)
pn_cmd: sta CXOP
        stx CXPN
        sty CXDST
        stz CXHOST
        JSLF xf_cg_flush
        JSLF xf_cg_tool
        php
        stz CXDST               ; the MS-DOS tools use cg_tool without these
        stz CXRAW
        plp
        rts
.macro PNCMD op, dst, max
        lda #max
        sta CXDMAX
        lda #op
        ldx #0
        ldy #dst
        jsr pn_cmd
.endmacro
; message for a command the card did not answer or turned down
pn_cerr:
        ldx #5
        lda CXERR
        cmp #15                 ; BUSY
        bne @1
        ldx #10
@1:     cmp #11                 ; UNSUPPORTED
        bne @2
        ldx #11
@2:     stx PNMSG
        rts

; fill the buffer for page PNTAB. PNVAL = 1 when the page can be drawn
pn_load:
        stz PNVAL
        stz PNMSG
        lda PNCARD
        beq *+3
        rts
        jsr pn_std
        lda PNTAB
        beq pn_ld0
        cmp #1
        bne *+5
        jmp pn_ld1
        cmp #2
        bne *+5
        jmp pn_ld2
        cmp #3
        bne *+5
        jmp pn_ld3
        stz PNOPEN              ; Tools: nothing to ask, the result box is empty
        inc PNVAL
        rts
pn_ld0: PNCMD $00, PN_PING, 4
        bcs pn_lde
        PNCMD $01, PN_STAT, 9
        bcs pn_lde
        jsr pn_ldinfo
        bcs pn_lde
        inc PNVAL
        rts
pn_lde: jmp pn_cerr
pn_ldinfo:
        PNCMD $08, PN_INFO, 96
        rts
; Wi-Fi: the network the card is on, then what it sees
pn_ld1: jsr pn_ldinfo
        bcs pn_lde
        inc PNVAL
        stz PNN
        stz PNSEL
        stz PNTOP
        lda #1                  ; "Looking for networks..."
        sta PNMSG
        CALL redraw_win
        jsr pn_std
        lda #900                ; the scan takes a few seconds
        sta CXTMO
        PNCMD $02, PN_DATA, PN_DMAX
        bcs pn_lde
        jsr pn_count
        stz PNMSG
        lda PNN
        bne @r
        lda #7
        sta PNMSG
@r:     rts
; networks in the scan reply that are in the buffer in full -> PNN
pn_count:
        stz PNN
        ldy #PN_DATA
        jsr pn_rd
        sta PNK
        lda CXLEN
        cmp #PN_DMAX
        bcc *+5
        lda #PN_DMAX
        clc
        adc #PN_DATA
        sta PNP                 ; end of what was kept
        ldy #PN_DATA+1
@l:     lda PNN
        cmp PNK
        bcs @r
        tya
        clc
        adc #3
        cmp PNP
        beq @in
        bcs @r
@in:    iny
        iny
        jsr pn_rd               ; length of the name
        sta PNQ
        tya
        sec
        adc PNQ
        cmp PNP
        beq @ok
        bcs @r
@ok:    tay
        inc PNN
        bra @l
@r:     rts
; network A of the scan reply -> A, Y = its place in the buffer bank
pn_rec: sta CALT
        ldy #PN_DATA+1
@l:     lda CALT
        beq @r
        iny
        iny
        jsr pn_rd
        sta CALI
        tya
        sec
        adc CALI
        tay
        dec CALT
        bra @l
@r:     tya
        rts
; Drives: the mount table, slot 3 shows four drives like the card's own menu
pn_ld2: lda #8
        sta PNN
        lda NCSLOT
        and #$0007
        cmp #3
        bne @n
        lda #4
        sta PNN
@n:     stz PNSEL
        stz PNI
@l:     lda PNI
        inc a
        sta CXPRE
        lda #PN_DREC
        sta CXDMAX
        lda PNI
        jsr pn_drec
        tay
        lda #$56                ; VOL_MOUNT_GET
        ldx #1
        jsr pn_cmd
        bcc *+5
        jmp pn_cerr
        inc PNI
        lda PNI
        cmp PNN
        bcc @l
        inc PNVAL
        rts
; drive A -> A = its record in the buffer bank
pn_drec:
        tax
        lda #PN_DATA
@l:     cpx #0
        beq @r
        clc
        adc #PN_DREC
        dex
        bra @l
@r:     rts
; Clock: the card's local time and the IIgs clock, read one after the other
pn_ld3: jsr pn_ldtime
        bcc *+5
        jmp pn_cerr
        ldy #PN_TIME
        jsr pn_rd
        beq @gs                 ; the card has no time yet
        jsr pn_secs
        JSLF xf_nt_split
        ldy #PN_CCLK
        lda NT_Y
        jsr pn_wr
        lda NT_Y+1
        jsr pn_wr
        lda NT_M
        inc a
        jsr pn_wr
        lda NT_D
        jsr pn_wr
        lda NT_H
        jsr pn_wr
        lda NT_MI
        jsr pn_wr
        lda NT_SE
        jsr pn_wr
@gs:    pha
        pha
        pha
        pha
        TOOL $0D03              ; ReadTimeHex
        pla                     ; second, minute
        sta PNX
        pla                     ; hour, year
        sta PNY
        pla                     ; day, month (both from 0)
        sta PNW
        pla
        lda PNY
        xba
        and #$00FF
        clc
        adc #1900
        sta PNQ
        ldy #PN_GCLK
        jsr pn_wr
        lda PNQ+1
        jsr pn_wr
        lda PNW+1
        inc a
        jsr pn_wr
        lda PNW
        inc a
        jsr pn_wr
        lda PNY
        jsr pn_wr
        lda PNX+1
        jsr pn_wr
        lda PNX
        jsr pn_wr
        inc PNVAL
        rts
pn_ldtime:
        PNCMD $0F, PN_TIME, 6
        rts
; the card's seconds since 1904 -> NT_S
pn_secs:
        ldy #PN_TIME+3
        jsr pn_rd
        xba
        sta NT_S
        ldy #PN_TIME+2
        jsr pn_rd
        ora NT_S
        sta NT_S
        ldy #PN_TIME+5
        jsr pn_rd
        xba
        sta NT_S+2
        ldy #PN_TIME+4
        jsr pn_rd
        ora NT_S+2
        sta NT_S+2
        rts

; ---------- open (Settings > CoGS) ----------
xf_pn_open:
        stz PNTAB
        stz PNSEL
        stz PNTOP
        stz PNSHOW
        stz PNN
        stz PNCARD
        JSLF xf_pn_card
        bcc @c
        sta PNCARD
        bra @w
@c:     ldy #PN_PSK             ; no password typed yet
        lda #0
        jsr pn_wr
        ldy #PN_HOST            ; and no host
        lda #0
        jsr pn_wr
@w:     stz PNCAP
        stz PNTOOL
        jsr pn_load
        jsr pn_find             ; already open: to the front
        bcc @new
        pha
        CALL win_unmin
        pla
        CALL win_front
        CALL redraw_all
        rtl
@new:   lda #PNKIND
        CALL win_open
        bcs @r
        lda NWIN
        dec a
        CALL recaddr
        sta PB
        ldy #R_X
        lda #(320-PN_W)/2
        sta (PB),y
        ldy #R_Y
        lda #8
        sta (PB),y
        ldy #R_W
        lda #PN_W
        sta (PB),y
        ldy #R_H
        lda #PN_H
        sta (PB),y
        lda NWIN
        dec a
        CALL win_load
@r:     CALL redraw_all
        rtl
pn_find:
        stz PNK
@l:     lda PNK
        cmp NWIN
        bcs @no
        CALL recaddr
        sta PB
        lda (PB)
        cmp #PNKIND
        beq @y
        inc PNK
        bra @l
@y:     lda PNK
        sec
        rts
@no:    clc
        rts

; window title and task button
xf_pn_title:
        jsr cb_clr
        lda #pn_ttl
        ldx #pn_ttl_en
        jsr cb_sl
        jsr cb_draw
        rtl

; ---------- the entry in the Settings window (settings.s) ----------
; cell at IX/IY: the gear, the name under it, marked when CPI = CPSEL
xf_pn_cell:
        stz PNJ                 ; row
@y:     stz PNI                 ; column
@x:     lda PNJ
        asl
        asl
        asl
        asl
        sec
        sbc PNJ                 ; *15
        clc
        adc PNI
        tax
        TBL pn_gear
        and #$00FF
        cmp #$10
        bcs @n
        CALL setcolor
        lda IX
        clc
        adc #22
        clc
        adc PNI
        tax
        lda IY
        clc
        adc PNJ
        tay
        CALL setpixel
@n:     inc PNI
        lda PNI
        cmp #15
        bcc @x
        inc PNJ
        lda PNJ
        cmp #15
        bcc @y
        jsr cb_clr
        lda #pn_cpn
        jsr cb_s
        jsr cb_wid
        sta PNW
        lsr
        sta PNQ
        lda IX
        clc
        adc #30
        sec
        sbc PNQ
        sta SX
        lda IY
        clc
        adc #19
        sta SY
        lda CPI
        cmp CPSEL
        bne @ns
        lda SX
        dec a
        sta RX
        lda SY
        dec a
        sta RY
        lda PNW
        inc a
        inc a
        sta RW
        lda #10
        sta RH
        lda #NAVY
        jsr pn_fill
        lda #WHITE
        bra @col
@ns:    lda #BLACK
@col:   CALL setcolor
        jsr cb_draw
        rtl
; "8 object(s)" in the Settings window's status line
xf_pn_cpobj:
        PTX WX+8, WY+WH-14, pn_obj
        rtl

; ---------- drawing ----------
pn_draw:
        BEVEL WX+4,WY+30,PN_W-8,118,WHITE,BLACK
        BEVEL WX+5,WY+31,PN_W-10,116,GRAY,DKGRAY
        stz PNI                 ; the tabs, the open one last
@t:     lda PNI
        cmp PNTAB
        beq @tn
        jsr pn_tab
@tn:    inc PNI
        lda PNI
        cmp #PN_NTAB
        bcc @t
        lda PNTAB
        sta PNI
        jsr pn_tab
        stz PNI                 ; the buttons
@b:     lda PNI
        jsr pn_has
        bcc @bn
        lda #0
        jsr pn_btn
@bn:    inc PNI
        lda PNI
        cmp #3
        bcc @b
        lda PNCARD
        beq @pg
        lda #BLACK              ; no card to talk to
        CALL setcolor
        lda #WY+82
        sta SY
        jsr cb_clr
        lda #pn_noc
        ldx #pn_noc_en
        ldy PNCARD
        cpy #2
        bne @m
        lda #pn_oth
        ldx #pn_oth_en
@m:     jsr cb_sl
        lda #WX+PN_W/2
        jmp cb_ctr
@pg:    lda PNVAL
        beq @msg
        lda PNTAB
        bne @p1
        jsr pn_pg0
        bra @msg
@p1:    cmp #1
        bne @p2
        jsr pn_pg1
        bra @msg
@p2:    cmp #2
        bne @p3
        jsr pn_pg2
        bra @msg
@p3:    cmp #3
        bne @p4
        jsr pn_pg3
        bra @msg
@p4:    jsr pn_pg4
@msg:   lda PNMSG               ; the line at the bottom of the page
        bne *+3
        rts
        dec a
        asl
        tax
        lda LANG
        beq @de
        TBL pn_msge
        bra @go
@de:    TBL pn_msgs
@go:    pha
        lda #BLACK
        CALL setcolor
        jsr cb_clr
        pla
        jsr cb_s
        lda #WX+10
        sta SX
        lda #WY+136
        sta SY
        jmp cb_draw

; tab PNI
pn_tabx: .word WX+6, WX+50, WX+88, WX+146, WX+184
pn_tabw: .word 42, 36, 56, 36, 38
pn_tabt: .addr pn_t0, pn_t1, pn_t2, pn_t3, pn_t4
pn_tabe: .addr pn_t0_en, pn_t1_en, pn_t2_en, pn_t3_en, pn_t4_en
pn_tab: lda PNI
        asl
        tax
        TBL pn_tabx
        sta PNX
        TBL pn_tabw
        sta PNW
        lda #WY+19
        sta PNY
        lda #11
        sta PNHT
        lda PNI
        cmp PNTAB
        bne @d
        dec PNX                 ; the open one is taller and wider
        dec PNX
        lda #WY+17
        sta PNY
        lda PNW
        clc
        adc #4
        sta PNW
        lda #13
        sta PNHT
@d:     jsr pn_r
        lda #GRAY
        jsr pn_fill
        lda #1                  ; left edge
        sta RW
        inc RY
        dec RH
        lda #WHITE
        jsr pn_fill
        lda PNX                 ; right edge
        clc
        adc PNW
        dec a
        sta RX
        lda #BLACK
        jsr pn_fill
        dec RX
        lda #DKGRAY
        jsr pn_fill
        lda PNX                 ; top edge
        inc a
        sta RX
        lda PNY
        sta RY
        lda PNW
        sec
        sbc #3
        sta RW
        lda #1
        sta RH
        lda #WHITE
        jsr pn_fill
        lda PNI
        cmp PNTAB
        bne @t
        lda #WY+30              ; open towards the page
        sta RY
        lda #GRAY
        jsr pn_fill
@t:     lda #BLACK
        CALL setcolor
        lda PNY
        clc
        adc #2
        sta SY
        lda PNI
        cmp PNTAB
        bne @u
        inc SY
@u:     jsr cb_clr
        lda PNI
        asl
        tax
        lda LANG
        beq @de
        TBL pn_tabe
        bra @go
@de:    TBL pn_tabt
@go:    jsr cb_s
        lda PNW
        lsr
        clc
        adc PNX
        jmp cb_ctr

; ---------- buttons: 0 Refresh / Scan, 1 Connect / Set clock, 2 OK ----------
pn_bx:  .word WX+62, WX+122, WX+182
pn_brect:
        asl
        tax
        TBL pn_bx
        sta RX
        lda #WY+152
        sta RY
        lda #54
        sta RW
        lda #14
        sta RH
        rts
; is there a button A on this page? C=1 yes
pn_has: cmp #2
        beq @y
        ldx PNCARD
        bne @n
        cmp #0
        beq @y
        lda PNTAB
        and #1
        bne @y
@n:     clc
        rts
@y:     sec
        rts
; draw button PNI, A=1 pressed
pn_btn: pha
        lda PNI
        jsr pn_brect
        pla
        jsr cal_bev
        jsr cb_clr
        lda PNI
        cmp #2
        bne @a
        lda #pn_bok
        jsr cb_s
        bra @t
@a:     cmp #1
        beq @b
        lda #pn_brf
        ldx #pn_brf_en
        ldy PNTAB
        cpy #4
        bne @a1
        lda #pn_brun            ; Tools: the button starts the tool
        ldx #pn_brun_en
        bra @s
@a1:    cpy #1
        bne @s
        lda #pn_bsc
        ldx #pn_bsc_en
        bra @s
@b:     lda #pn_bcn
        ldx #pn_bcn_en
        ldy PNTAB
        cpy #1
        beq @s
        lda #pn_bcl
        ldx #pn_bcl_en
@s:     jsr cb_sl
@t:     lda #BLACK
        CALL setcolor
        lda RY
        clc
        adc #3
        sta SY
        lda RW
        lsr
        clc
        adc RX
        jmp cb_ctr

; ---------- signal strength: four bars at PNX/PNY ----------
; A = the card's rssi byte, PNC = color of the bars, PNHT = color of the rest
pn_bars:
        ldx #0
        cmp #$80                ; 0 and above: not known
        bcc @lv
        eor #$00FF
        inc a                   ; dB below 0
        ldx #4
        cmp #56
        bcc @lv
        dex
        cmp #68
        bcc @lv
        dex
        cmp #79
        bcc @lv
        dex
@lv:    stx PNQ
        stz PNP
@l:     lda PNP                 ; bar PNP: 2 wide, 2 + 2n high, on the base line
        asl
        clc
        adc PNP
        clc
        adc PNX
        sta RX
        lda #2
        sta RW
        lda PNP
        inc a
        asl
        sta RH
        lda PNY
        clc
        adc #8
        sec
        sbc RH
        sta RY
        lda PNC
        ldx PNP
        cpx PNQ
        bcc @c
        lda PNHT
@c:     jsr pn_fill
        inc PNP
        lda PNP
        cmp #4
        bcc @l
        rts

; ---------- page 0: Status ----------
pn_pg0: PROW 0, pn_l_card
        lda #pn_s_slot
        ldx #pn_s_slot_en
        jsr cb_sl
        lda NCSLOT
        and #$0007
        ldx #1
        jsr cb_num
        lda #pn_s_fw
        ldx #pn_s_fw_en
        jsr cb_sl
        ldy #PN_PING
        jsr pn_rd
        ldx #1
        jsr cb_num
        lda #'.'
        jsr cb_ch
        ldy #PN_PING+1
        jsr pn_rd
        ldx #2
        jsr cb_num
        jsr cb_draw
        PROW 1, pn_l_net
        ldy #PN_INFO
        jsr pn_rd
        cmp #2
        bne @l1
        lda #pn_s_up
        ldx #pn_s_up_en
        bra @ls
@l1:    cmp #1
        bne @l0
        lda #pn_s_join
        ldx #pn_s_join_en
        bra @ls
@l0:    lda #pn_s_down
        ldx #pn_s_down_en
@ls:    jsr cb_sl
        jsr cb_draw
        PROW 2, pn_l_wifi
        jsr pn_ssid
        bcc @sd
        lda #'-'
        jsr cb_ch
@sd:    jsr cb_draw
        PROW 3, pn_l_sig
        ldy #PN_INFO+28
        jsr pn_rd
        bne @sg
        lda #'-'
        jsr cb_ch
        jsr cb_draw
        bra @ip
@sg:    ldy #PN_INFO+27
        jsr pn_rd
        cmp #$80
        bcc @sp
        pha
        lda #'-'
        jsr cb_ch
        pla
        eor #$00FF
        inc a
@sp:    ldx #1
        jsr cb_num
        lda #pn_s_dbm
        jsr cb_s
        jsr cb_draw
        lda #WX+150
        sta PNX
        lda #WY+35+30
        sta PNY
        lda #BLACK
        sta PNC
        lda #WHITE
        sta PNHT
        ldy #PN_INFO+27
        jsr pn_rd
        jsr pn_bars
@ip:    PROW 4, pn_l_ip
        ldy #PN_INFO+1
        jsr pn_ip
        jsr cb_draw
        PROW 5, pn_l_mask
        ldy #PN_INFO+5
        jsr pn_ip
        jsr cb_draw
        PROW 6, pn_l_gw
        ldy #PN_INFO+9
        jsr pn_ip
        jsr cb_draw
        PROW 7, pn_l_dns
        ldy #PN_INFO+13
        jsr pn_ip
        jsr cb_draw
        ldy #PN_INFO+17         ; a second server, if the card has one
        jsr pn_rd
        sta PNQ
        ldy #PN_INFO+19
        jsr pn_rd
        ora PNQ
        ldy #PN_INFO+18
        sta PNQ
        jsr pn_rd
        ora PNQ
        ldy #PN_INFO+20
        sta PNQ
        jsr pn_rd
        ora PNQ
        beq @mac
        lda #WY+35+80
        sta SY
        jsr pn_val
        ldy #PN_INFO+17
        jsr pn_ip
        jsr cb_draw
@mac:   PROW 9, pn_l_mac
        stz PNK
@m:     lda PNK
        clc
        adc #PN_INFO+21
        tay
        jsr pn_rd
        jsr pn_hex
        inc PNK
        lda PNK
        cmp #6
        bcs @md
        lda #':'
        jsr cb_ch
        bra @m
@md:    jsr cb_draw
        PROW 10, pn_l_mem
        ldy #PN_STAT+7
        jsr pn_rd
        xba
        sta PNQ
        ldy #PN_STAT+6
        jsr pn_rd
        ora PNQ
        ldx #1
        jsr cb_num
        lda #pn_s_kb
        ldx #pn_s_kb_en
        jsr cb_sl
        jmp cb_draw

; ---------- page 1: Wi-Fi ----------
pn_pg1: PTX WX+10, WY+35, pn_l_conn
        lda #WX+84
        sta SX
        jsr cb_clr
        ldy #PN_INFO
        jsr pn_rd
        cmp #2
        bne @none
        jsr pn_ssid
        bcc @cd
@none:  lda #pn_s_none
        ldx #pn_s_none_en
        jsr cb_sl
@cd:    jsr cb_draw
        RECT WX+10,WY+46,220,64
        jsr cal_sunk
        stz PNI
@row:   lda PNI
        clc
        adc PNTOP
        sta PNJ
        cmp PNN
        bcc *+5
        jmp @rows
        lda PNI                 ; *10
        asl
        sta PNY
        asl
        asl
        clc
        adc PNY
        clc
        adc #WY+48
        sta PNY
        lda #BLACK
        sta PNC
        lda #GRAY
        sta PNHT
        lda PNJ
        cmp PNSEL
        bne @ns
        lda #WX+12
        sta RX
        lda PNY
        sta RY
        lda #203
        sta RW
        lda #10
        sta RH
        lda #NAVY
        jsr pn_fill
        lda #WHITE
        sta PNC
        lda #DKGRAY
        sta PNHT
@ns:    lda PNJ
        jsr pn_rec
        sta PNK
        tay
        iny
        jsr pn_rd               ; secured: a padlock
        beq @nm
        lda PNC
        CALL setcolor
        lda #WX+15
        sta RX
        lda PNY
        inc a
        sta RY
        lda #3
        sta RW
        lda #1
        sta RH
        CALL fillrect
        inc RY
        lda #1
        sta RW
        lda #2
        sta RH
        CALL fillrect
        lda #WX+17
        sta RX
        CALL fillrect
        lda #WX+14
        sta RX
        lda PNY
        clc
        adc #4
        sta RY
        lda #5
        sta RW
        lda #4
        sta RH
        CALL fillrect
@nm:    jsr cb_clr              ; the name
        ldy PNK
        iny
        iny
        jsr pn_rd
        cmp #31
        bcc *+5
        lda #30
        sta PNQ
        lda PNK
        clc
        adc #3
        tay
        jsr pn_chars
        lda #WX+24
        sta SX
        lda PNY
        inc a
        sta SY
        lda PNC
        CALL setcolor
        jsr cb_draw
        lda #WX+200
        sta PNX
        inc PNY
        ldy PNK
        jsr pn_rd
        jsr pn_bars
        inc PNI
        lda PNI
        cmp #PN_VIS
        bcs @rows
        jmp @row
@rows:  lda PNN                 ; more than fit: two small arrows
        cmp #PN_VIS+1
        bcs *+5
        jmp @pw
        RECT WX+217,WY+48,11,11
        lda #0
        jsr cal_bev
        PFILL WX+222,WY+51,1,1,BLACK
        PFILL WX+221,WY+52,3,1,BLACK
        PFILL WX+220,WY+53,5,1,BLACK
        PFILL WX+219,WY+54,7,1,BLACK
        RECT WX+217,WY+97,11,11
        lda #0
        jsr cal_bev
        PFILL WX+219,WY+100,7,1,BLACK
        PFILL WX+220,WY+101,5,1,BLACK
        PFILL WX+221,WY+102,3,1,BLACK
        PFILL WX+222,WY+103,1,1,BLACK
@pw:    PTX WX+10, WY+117, pn_l_pw
        RECT WX+62,WY+114,124,13
        jsr cal_sunk
        jsr cb_clr
        ldy #PN_PSK
        jsr pn_rd
        sta PNQ                 ; length; the last 20 are shown
        stz PNK
        cmp #21
        bcc @pc
        sbc #20
        sta PNK
@pc:    lda PNK
        cmp PNQ
        bcs @pd
        lda #'*'
        ldx PNSHOW
        beq @ps
        lda PNK
        clc
        adc #PN_PSK+1
        tay
        jsr pn_rd
@ps:    jsr cb_ch
        inc PNK
        bra @pc
@pd:    lda #BLACK
        CALL setcolor
        lda #WX+65
        sta SX
        lda #WY+117
        sta SY
        jsr cb_draw
        jsr cb_wid              ; the cursor after the text
        clc
        adc #WX+66
        sta RX
        lda #WY+116
        sta RY
        lda #1
        sta RW
        lda #9
        sta RH
        lda #BLACK
        jsr pn_fill
        RECT WX+192,WY+116,9,9
        jsr cal_sunk
        lda PNSHOW
        bne *+5
        jmp @sh
        PFILL WX+194,WY+119,1,3,BLACK
        PFILL WX+195,WY+120,1,3,BLACK
        PFILL WX+196,WY+119,1,3,BLACK
        PFILL WX+197,WY+118,1,3,BLACK
        PFILL WX+198,WY+117,1,3,BLACK
@sh:    PTX WX+204, WY+117, pn_l_show
        rts

; ---------- page 2: Drives ----------
pn_pg2: lda #WX+10
        sta RX
        lda #WY+35
        sta RY
        lda #220
        sta RW
        lda PNN                 ; *10 + 4
        asl
        sta RH
        asl
        asl
        clc
        adc RH
        clc
        adc #4
        sta RH
        jsr cal_sunk
        stz PNI
@row:   lda PNI
        cmp PNN
        bcc *+5
        jmp @url
        asl
        sta PNY
        asl
        asl
        clc
        adc PNY
        clc
        adc #WY+37
        sta PNY
        lda #BLACK
        sta PNC
        lda PNI
        cmp PNSEL
        bne @ns
        lda #WX+12
        sta RX
        lda PNY
        sta RY
        lda #216
        sta RW
        lda #10
        sta RH
        lda #NAVY
        jsr pn_fill
        lda #WHITE
        sta PNC
@ns:    lda PNC
        CALL setcolor
        lda PNY
        inc a
        sta SY
        lda #WX+16
        sta SX
        jsr cb_clr
        lda PNI
        inc a
        ldx #1
        jsr cb_num
        jsr cb_draw
        jsr cb_clr
        lda PNI
        jsr pn_durl             ; PNK = start, PNQ = characters kept
        bcs @emp
        lda PNK                 ; the file's name: what follows the last slash
        clc
        adc PNQ
        sta PNP
@f:     lda PNP
        cmp PNK
        beq @nm
        dec a
        tay
        jsr pn_rd
        cmp #'/'
        beq @nm
        dec PNP
        bra @f
@nm:    lda PNK
        clc
        adc PNQ
        sec
        sbc PNP
        cmp #39
        bcc *+5
        lda #38
        sta PNQ
        ldy PNP
        jsr pn_chars
        bra @dn
@emp:   lda #pn_s_empty
        ldx #pn_s_empty_en
        jsr cb_sl
@dn:    lda #WX+34
        sta SX
        jsr cb_draw
        inc PNI
        jmp @row
@url:   lda PNSEL               ; the selected drive's address in full, two lines
        jsr pn_durl
        bcc *+3
        rts
        lda #BLACK
        CALL setcolor
        lda PNQ
        sta PNJ                 ; characters left
        lda #WY+125
        sta SY
        jsr @line
        lda PNJ
        bne *+3
        rts
        lda #WY+135
        sta SY
@line:  jsr cb_clr
        lda PNJ
        cmp #47
        bcc *+5
        lda #46
        sta PNQ
        lda PNJ
        sec
        sbc PNQ
        sta PNJ
        ldy PNK
        lda PNK
        clc
        adc PNQ
        sta PNK
        jsr pn_chars
        lda SY                  ; more than two lines: three dots
        cmp #WY+135
        bne @ld
        lda PNJ
        beq @ld
        lda #pn_s_dots
        jsr cb_s
        stz PNJ
@ld:    lda #WX+10
        sta SX
        jmp cb_draw
; drive A: PNK = where its URL starts, PNQ = how much of it is in the buffer.
; C=1: nothing is mounted there
pn_durl:
        jsr pn_drec
        sta PNK
        tay
        jsr pn_rd               ; the card's result
        bne @no
        ldy PNK
        iny
        iny
        jsr pn_rd
        beq @no
        cmp #PN_DREC-3+1
        bcc *+5
        lda #PN_DREC-3
        sta PNQ
        lda PNK
        clc
        adc #3
        sta PNK
        clc
        rts
@no:    sec
        rts

; ---------- page 3: Clock ----------
pn_pg3: PTX WX+12, WY+38, pn_l_cclk
        lda #WX+104
        sta SX
        jsr cb_clr
        ldy #PN_TIME
        jsr pn_rd
        bne @ct
        lda #pn_s_notime
        ldx #pn_s_notime_en
        jsr cb_sl
        bra @cd
@ct:    ldy #PN_CCLK
        jsr pn_date
@cd:    jsr cb_draw
        PTX WX+12, WY+50, pn_l_gclk
        lda #WX+104
        sta SX
        jsr cb_clr
        ldy #PN_GCLK
        jsr pn_date
        jsr cb_draw
        PTX WX+12, WY+62, pn_l_auto
        lda #WX+104
        sta SX
        jsr cb_clr
        ldy #PN_TIME+1
        jsr pn_rd
        beq @no
        lda #pn_s_yes
        ldx #pn_s_yes_en
        bra @yn
@no:    lda #pn_s_no
        ldx #pn_s_no_en
@yn:    jsr cb_sl
        jsr cb_draw
        PTX WX+12, WY+84, pn_n1
        PTX WX+12, WY+94, pn_n2
        rts
; the clock record at Y as date and time
pn_date:
        sty PNP
        lda LANG
        bne @en
        lda #3
        jsr @f2
        lda #'.'
        jsr cb_ch
        lda #2
        jsr @f2
        lda #'.'
        jsr cb_ch
        bra @y
@en:    lda #2
        jsr @f2
        lda #'/'
        jsr cb_ch
        lda #3
        jsr @f2
        lda #'/'
        jsr cb_ch
@y:     lda #1
        jsr @f
        xba
        sta PNQ
        lda #0
        jsr @f
        ora PNQ
        ldx #4
        jsr cb_num
        lda #' '
        jsr cb_ch
        lda #' '
        jsr cb_ch
        lda #4
        jsr @f2
        lda #':'
        jsr cb_ch
        lda #5
        jsr @f2
        lda #':'
        jsr cb_ch
        lda #6
@f2:    jsr @f
        ldx #2
        jmp cb_num
@f:     clc
        adc PNP
        tay
        jmp pn_rd

; ---------- page 4: Tools ----------
; The MS-DOS prompt's network commands (doscogs.inc), started from here.
; The host field is the command's argument; while a tool runs, x4_put
; hands every character to pn_out, which keeps the text as lines in the
; buffer bank (PN_DATA, PN_TLN records of PN_TLW bytes) and shows them
; in the box
pn_tbx: .word WX+10, WX+47, WX+84, WX+121, WX+158, WX+195
pn_tbt: .addr pn_tl0, pn_tl1, pn_tl2, pn_tl3, pn_tl4, pn_tl5
pn_tbe: .addr pn_tl0, pn_tl1, pn_tl2, pn_tl3, pn_tl4_en, pn_tl5
pn_ttab: .addr c_ping, c_tracert, c_nslook, c_port, c_myip, c_nettest
; the MS-DOS texts' umlauts and the font's: code there, code here
pn_cp:  .byte $84,$80, $94,$81, $81,$82, $8E,$83, $99,$84, $9A,$85, $E1,$86, 0,0
; button of tool A
pn_trect:
        asl
        tax
        TBL pn_tbx
        sta RX
        lda #WY+49
        sta RY
        lda #35
        sta RW
        lda #13
        sta RH
        rts
; line A of the result -> A = its record in the buffer bank (PN_TLW = 56)
pn_tlast:
        lda PNN
        dec a
pn_trec:
        asl
        asl
        asl
        sta PNY
        asl
        asl
        asl
        sec
        sbc PNY
        clc
        adc #PN_DATA
        rts
pn_pg4: PTX WX+10, WY+36, pn_l_host
        RECT WX+44,WY+33,186,13
        jsr cal_sunk
        jsr cb_clr
        ldy #PN_HOST
        jsr pn_rd
        sta PNQ                 ; length; the last 28 are shown
        stz PNK
        cmp #29
        bcc @hc
        sbc #28
        sta PNK
@hc:    lda PNK
        cmp PNQ
        bcs @hd
        clc
        adc #PN_HOST+1
        tay
        jsr pn_rd
        jsr cb_ch
        inc PNK
        bra @hc
@hd:    lda #BLACK
        CALL setcolor
        lda #WX+47
        sta SX
        lda #WY+36
        sta SY
        jsr cb_draw
        jsr cb_wid              ; the cursor after the text
        clc
        adc #WX+48
        sta RX
        lda #WY+35
        sta RY
        lda #1
        sta RW
        lda #9
        sta RH
        lda #BLACK
        jsr pn_fill
        stz PNI                 ; the tools; the picked one is shown pressed
@tb:    lda PNI
        jsr pn_trect
        lda #0
        ldx PNI
        cpx PNTOOL
        bne *+5
        lda #1
        jsr cal_bev
        jsr cb_clr
        lda PNI
        asl
        tax
        lda LANG
        beq @de
        TBL pn_tbe
        bra @go
@de:    TBL pn_tbt
@go:    jsr cb_s
        lda #BLACK
        CALL setcolor
        lda #WY+52
        sta SY
        lda PNI
        asl
        tax
        TBL pn_tbx
        clc
        adc #17
        ldx PNI
        cpx PNTOOL
        bne @up
        inc a                   ; pressed: one dot to the right and down
        inc SY
@up:    jsr cb_ctr
        inc PNI
        lda PNI
        cmp #6
        bcc @tb
        RECT WX+10,WY+65,207,76 ; the result
        jsr cal_sunk
        lda PNN
        ora PNCAP
        bne @ls
        lda #DKGRAY             ; nothing yet: what the page is for
        CALL setcolor
        lda #WX+13
        sta SX
        lda #WY+68
        sta SY
        jsr cb_clr
        lda #pn_thint
        ldx #pn_thint_en
        jsr cb_sl
        jsr cb_draw
        lda #WX+13
        sta SX
        lda #WY+78
        sta SY
        jsr cb_clr
        lda #pn_thin2
        ldx #pn_thin2_en
        jsr cb_sl
        jmp cb_draw
@ls:    stz PNI
@ln:    lda PNI
        clc
        adc PNTOP
        cmp PNN
        bcs @lx
        jsr pn_trec
        sta PNK
        tay
        jsr pn_rd
        sta PNQ
        jsr cb_clr
@lc:    lda PNQ
        beq @ld
        inc PNK
        ldy PNK
        jsr pn_rd
        jsr cb_ch
        dec PNQ
        bra @lc
@ld:    lda #BLACK
        CALL setcolor
        lda #WX+13
        sta SX
        lda PNI                 ; ten dots a line
        asl
        sta SY
        asl
        asl
        clc
        adc SY
        clc
        adc #WY+68
        sta SY
        jsr cb_draw
        inc PNI
        lda PNI
        cmp #PN_TVIS
        bcc @ln
@lx:    lda PNN                 ; more than fit: two small arrows
        cmp #PN_TVIS+1
        bcs *+3
        rts
        RECT WX+219,WY+65,11,11
        lda #0
        jsr cal_bev
        PFILL WX+224,WY+68,1,1,BLACK
        PFILL WX+223,WY+69,3,1,BLACK
        PFILL WX+222,WY+70,5,1,BLACK
        PFILL WX+221,WY+71,7,1,BLACK
        RECT WX+219,WY+130,11,11
        lda #0
        jsr cal_bev
        PFILL WX+221,WY+133,7,1,BLACK
        PFILL WX+222,WY+134,5,1,BLACK
        PFILL WX+223,WY+135,3,1,BLACK
        PFILL WX+224,WY+136,1,1,BLACK
        rts

; start tool PNTOOL with the host field as its argument
pn_run: lda PNCARD
        beq *+3
        rts
        ldy #PN_HOST
        jsr pn_rd
        sta DSLN_
        stz DSA_
        ldx #0
@c:     cpx DSLN_
        bcs @cd
        phx
        txa
        clc
        adc #PN_HOST+1
        tay
        jsr pn_rd
        plx
        sep #$20
        sta DSLINE_,x
        rep #$20
        jsr d_upc
        sep #$20
        sta DSUP_,x
        rep #$20
        inx
        bra @c
@cd:    stz PNN
        stz PNTOP
        stz PNOPEN
        lda #1
        sta PNCAP
        CALL redraw_win
        lda PNTOOL
        asl
        tax
        jsr (pn_ttab,x)
        lda #10                 ; the last line is done
        jsr pn_out
        stz PNCAP
        stz DSLN_
        CALL redraw_win
        rts

; a character of the tool's text (from x4_put while PNCAP is set). X, Y and
; the pointers a command may hold across a character stay as they were
pn_out: phx
        phy
        and #$00FF
        sta PNC
        lda PSRC
        pha
        lda PSRC+2
        pha
        lda PDST
        pha
        lda PDST+2
        pha
        lda LP2
        pha
        lda LP2+2
        pha
        jsr pn_out1
        pla
        sta LP2+2
        pla
        sta LP2
        pla
        sta PDST+2
        pla
        sta PDST
        pla
        sta PSRC+2
        pla
        sta PSRC
        ply
        plx
        rts
pn_out1:
        lda PNC
        cmp #10
        bne @c
        lda PNOPEN              ; end of a line; empty lines are left out
        beq @r
        stz PNOPEN
        jsr pn_tlast
        tay
        jsr pn_rd
        beq @e
        jmp pn_tshow
@e:     dec PNN                 ; opened by a break, nothing came after
@r:     rts
@c:     cmp #$20
        bcc @r                  ; no other control characters
        cmp #$7F
        bcc @ok
        ldx #0                  ; an umlaut of the MS-DOS texts
@u:     TBL pn_cp
        sta PNP
        and #$00FF
        beq @uq
        cmp PNC
        beq @uf
        inx
        inx
        bra @u
@uq:    lda #'?'
        bra @us
@uf:    lda PNP
        xba
        and #$00FF
@us:    sta PNC
@ok:    lda PNOPEN
        bne @o
        lda PNC
        cmp #' '
        beq @r                  ; no spaces at the start of a line
        jsr pn_tnew
@o:     jsr pn_tlast
        sta PNK
        tay
        jsr pn_rd
        cmp #PN_TLW-1
        bcc @ap
        stz PNOPEN              ; the record is full: the next line
        bra @ok
@ap:    inc a
        sta PNQ                 ; the line's new length
        ldy PNK
        jsr pn_wr
        lda PNK
        clc
        adc PNQ
        tay
        lda PNC
        jsr pn_wr
        lda PNK                 ; does it still fit the box?
        sta PDST
        lda NWB
        sta PDST+2
        JSLF xf_ui_w2
        cmp #PN_TPIX+1
        bcs @wr
        rts
; too wide: break at a space in the line's last 16 characters, or before
; the last character. PNP = characters that stay, PNJ = 1 a space is dropped
@wr:    lda PNQ
        dec a
        sta PNP
        stz PNJ
        lda PNQ
        sta PNI
        ldx #16
@sp:    lda PNI
        cmp #2
        bcc @brk
        clc
        adc PNK
        tay
        jsr pn_rd
        cmp #' '
        beq @fs
        dec PNI
        dex
        bne @sp
        bra @brk
@fs:    lda PNI
        dec a
        sta PNP
        inc PNJ
@brk:   ldy PNK
        lda PNP
        jsr pn_wr
        jsr pn_tnew             ; the new line is the record after the old one
        jsr pn_tlast
        sta PNK
        lda PNP
        clc
        adc PNJ
        sta PNI                 ; characters done in the old line
        stz PNX                 ; length of the new one
@cp:    lda PNI
        cmp PNQ
        bcs @cd
        inc PNI
        lda PNK
        sec
        sbc #PN_TLW
        clc
        adc PNI
        tay
        jsr pn_rd
        pha
        inc PNX
        lda PNK
        clc
        adc PNX
        tay
        pla
        jsr pn_wr
        bra @cp
@cd:    ldy PNK
        lda PNX
        jsr pn_wr
        jmp pn_tshow
; a new, empty line at the end of the result. With PN_TLN lines the first goes
pn_tnew:
        lda PNN
        cmp #PN_TLN
        bcc @room
        ldy #PN_DATA
@mv:    phy
        tya
        clc
        adc #PN_TLW
        tay
        jsr pn_rd
        ply
        jsr pn_wr
        cpy #PN_DATA+PN_TLW*(PN_TLN-1)
        bcc @mv
        dec PNN
@room:  inc PNN
        jsr pn_tlast
        tay
        lda #0
        jsr pn_wr
        lda #1
        sta PNOPEN
        rts
; a line is done: the last lines into sight, and only the box drawn again
pn_tshow:
        stz PNTOP
        lda PNN
        sec
        sbc #PN_TVIS
        bcc @t
        sta PNTOP
@t:     lda NWIN
        dec a
        CALL recaddr
        sta PB
        ldy #R_X
        lda (PB),y
        clc
        adc #10
        sta KL
        clc
        adc #207
        sta KR
        ldy #R_Y
        lda (PB),y
        clc
        adc #65
        sta KT
        clc
        adc #76
        sta KB
        CALL redraw_rect
        rts

; a click on the Tools page
pn_tclick:
        stz PNI
@t:     lda PNI
        jsr pn_trect
        CALL inrect
        bcs @hit
        inc PNI
        lda PNI
        cmp #6
        bcc @t
        lda PNN
        cmp #PN_TVIS+1
        bcc @r
        HIT WX+219,WY+65,11,11
        bcc @dn
        lda PNTOP
        beq @r
        dec PNTOP
        bra @rd
@dn:    HIT WX+219,WY+130,11,11
        bcc @r
        lda PNTOP
        clc
        adc #PN_TVIS
        cmp PNN
        bcs @r
        inc PNTOP
@rd:    CALL redraw_win
@r:     rtl
@hit:   lda PNI
        sta PNTOOL
        jsr pn_run
        rtl
; a key on the Tools page (A): Return starts the tool, up and down move the
; result, Delete takes a character off the host, the rest is typed into it
pn_tkey:
        ldx PNCARD
        beq @c
        cmp #$0D
        bne @r
        CALL close_win
@r:     rtl
@c:     cmp #$0D
        bne @k1
        jsr pn_run
        rtl
@k1:    cmp #$0B
        bne @k2
        lda PNTOP
        beq @r
        dec PNTOP
        bra @rd
@k2:    cmp #$0A
        bne @k3
        lda PNTOP
        clc
        adc #PN_TVIS
        cmp PNN
        bcs @r
        inc PNTOP
@rd:    CALL redraw_win
        rtl
@k3:    sta PNK
        ldy #PN_HOST
        jsr pn_rd
        sta PNQ
        lda PNK
        cmp #$7F
        bne @k4
        lda PNQ
        beq @r
        dec a
        ldy #PN_HOST
        jsr pn_wr
        bra @rd
@k4:    cmp #$20
        bcc @r
        cmp #$7F
        bcs @r
        lda PNQ
        cmp #63
        bcs @r
        inc a
        ldy #PN_HOST
        jsr pn_wr
        lda PNQ
        clc
        adc #PN_HOST+1
        tay
        lda PNK
        jsr pn_wr
        bra @rd

; ---------- actions ----------
; show page A
pn_settab:
        sta PNTAB
        stz PNSEL
        stz PNTOP
        stz PNN
        jsr pn_load
        CALL redraw_win
        rts
pn_next:
        lda PNTAB
        inc a
        cmp #PN_NTAB
        bcc pn_settab
        lda #0
        bra pn_settab
pn_prev:
        lda PNTAB
        bne *+5
        lda #PN_NTAB
        dec a
        bra pn_settab
; Refresh, or Scan on the Wi-Fi page
pn_refresh:
        lda PNSEL
        pha
        jsr pn_load
        pla
        ldx PNTAB
        cpx #2
        bne @r
        sta PNSEL               ; Drives: the row stays where it was
@r:     CALL redraw_win
        rts
; forget the password (another network was picked)
pn_nopw:
        ldy #PN_PSK
        lda #0
        jmp pn_wr
; Connect: join the selected network, and have the card keep it
pn_join:
        lda PNVAL
        beq @x
        lda PNSEL
        cmp PNN
        bcc @go
@x:     rts
@go:    jsr pn_rec
        tay
        iny
        jsr pn_rd               ; secured
        beq @pl
        ldy #PN_PSK
        jsr pn_rd
        bne @pl
        lda #12                 ; "Type the password first."
        sta PNMSG
        CALL redraw_win
        rts
@pl:    lda #2                  ; "Connecting..."
        sta PNMSG
        CALL redraw_win         ; (drawing uses PNK..PNW, so the frame is built after it)
        lda PNSEL
        jsr pn_rec
        sta PNP
        tay
        iny
        iny
        jsr pn_rd
        sta PNK                 ; length of the name
        ldy #PN_PSK
        jsr pn_rd
        sta PNQ                 ; length of the password
        ldy #PN_REQ             ; name length, name, password length, password
        lda PNK
        jsr pn_wr
        stz PNI
@c1:    lda PNI
        cmp PNK
        bcs @c2
        clc
        adc PNP
        clc
        adc #3
        tay
        jsr pn_rd
        pha
        lda PNI
        clc
        adc #PN_REQ+1
        tay
        pla
        jsr pn_wr
        inc PNI
        bra @c1
@c2:    lda PNK
        clc
        adc #PN_REQ+1
        tay
        lda PNQ
        jsr pn_wr
        sty PNW                 ; where the password goes
        stz PNI
@c3:    lda PNI
        cmp PNQ
        bcs @c4
        clc
        adc #PN_PSK+1
        tay
        jsr pn_rd
        pha
        lda PNI
        clc
        adc PNW
        tay
        pla
        jsr pn_wr
        inc PNI
        bra @c3
@c4:    lda #2400               ; the card tries for 30 s
        sta CXTMO
        jsr @len
        PNCMD $03, PN_RES, 1
        bcs @fail
        ldy #PN_RES
        jsr pn_rd
        bne @bad
        lda #600                ; joined: keep it on the card
        sta CXTMO
        jsr @len
        PNCMD $04, PN_RES, 1
        bcs @ns
        ldy #PN_RES
        jsr pn_rd
        bne @ns
        lda #3
        bra @done
@ns:    lda #6
        bra @done
@fail:  lda CXERR               ; an error frame: the card could not join
        bne @bad
        lda #5                  ; nothing came back
        bra @done
@bad:   lda #4
@done:  pha
        jsr pn_std
        jsr pn_ldinfo           ; the network the card is on now
        JSLF xf_pn_netup
        pla
        sta PNMSG
        CALL redraw_all
        rts
@len:   ldy #PN_REQ             ; the frame in the buffer: CXSRC, CXRAW
        jsr pn_rd
        sta PNQ
        clc
        adc #PN_REQ+1
        tay
        jsr pn_rd
        clc
        adc PNQ
        inc a
        inc a
        sta CXRAW
        lda #PN_REQ
        sta CXSRC
        rts
; Set clock: the card's time, read now, into the IIgs clock
pn_setclk:
        jsr pn_std
        jsr pn_ldtime
        bcc @a
        jsr pn_cerr
        CALL redraw_win
        rts
@a:     ldy #PN_TIME
        jsr pn_rd
        bne @v
        lda #9                  ; "The card has no time yet."
        sta PNMSG
        CALL redraw_win
        rts
@v:     jsr pn_secs
        JSLF xf_nt_write
        jsr pn_load
        lda PNVAL
        beq @r
        lda #8
        sta PNMSG
@r:     CALL redraw_all
        rts

; ---------- click ----------
pn_click:
        stz PNI                 ; a tab
@t:     lda PNI
        asl
        tax
        TBL pn_tabx
        sta RX
        TBL pn_tabw
        sta RW
        lda #WY+17
        sta RY
        lda #13
        sta RH
        CALL inrect
        bcc @tn
        lda PNI
        cmp PNTAB
        beq @tr
        jsr pn_settab
@tr:    rtl
@tn:    inc PNI
        lda PNI
        cmp #PN_NTAB
        bcc @t
        stz PNI                 ; a button
@b:     lda PNI
        jsr pn_has
        bcc @bn
        lda PNI
        jsr pn_brect
        CALL inrect
        bcs @bh
@bn:    inc PNI
        lda PNI
        cmp #3
        bcc @b
        bra @page
@bh:    lda #1                  ; shown pressed
        jsr pn_btn
        lda PNI
        cmp #2
        bne @b0
        CALL close_win
        rtl
@b0:    cmp #0
        bne @b1
        lda PNTAB
        cmp #4
        bne @brf
        jsr pn_run
        rtl
@brf:   jsr pn_refresh
        rtl
@b1:    lda PNTAB
        cmp #1
        bne @bc
        jsr pn_join
        rtl
@bc:    jsr pn_setclk
        rtl
@page:  lda PNCARD
        bne @r
        lda PNVAL
        beq @r
        lda PNTAB
        cmp #4
        bne *+5
        jmp pn_tclick
        cmp #1
        beq @wifi
        cmp #2
        beq @drv
@r:     rtl
@drv:   lda #WX+12              ; a drive
        sta RX
        lda #WY+37
        sta RY
        lda #216
        sta RW
        lda PNN
        asl
        sta RH
        asl
        asl
        clc
        adc RH
        sta RH
        CALL inrect
        bcc @r
        lda #WY+37
        jsr pn_rowof
        sta PNSEL
        CALL redraw_win
        rtl
@wifi:  HIT WX+12,WY+48,203,PN_VIS*10
        bcc @w1
        lda #WY+48              ; a network
        jsr pn_rowof
        clc
        adc PNTOP
        cmp PNN
        bcs @r
        cmp PNSEL
        beq @r
        sta PNSEL
        jsr pn_nopw
        stz PNMSG
        CALL redraw_win
        rtl
@w1:    lda PNN
        cmp #PN_VIS+1
        bcc @w3
        HIT WX+217,WY+48,11,11
        bcc @w2
        lda PNTOP
        beq @r2
        dec PNTOP
        CALL redraw_win
@r2:    rtl
@w2:    HIT WX+217,WY+97,11,11
        bcc @w3
        lda PNTOP
        clc
        adc #PN_VIS
        cmp PNN
        bcs @r2
        inc PNTOP
        CALL redraw_win
        rtl
@w3:    HIT WX+190,WY+114,44,13 ; "Show"
        bcc @r2
        lda PNSHOW
        eor #1
        sta PNSHOW
        CALL redraw_win
        rtl
; row under the mouse in a list that starts at Y = A, ten lines a row
pn_rowof:
        sta PNQ
        CALL lmy
        sec
        sbc PNQ
        ldx #0
@d:     cmp #10
        bcc @e
        sbc #10
        inx
        bra @d
@e:     txa
        rts

; ---------- keys ----------
; Esc closes, the arrows left/right change the page, up/down move in
; the list. On the Wi-Fi page what is typed goes to the password, Delete
; takes a character away and Return connects. Elsewhere Return closes, R
; is Refresh and on the Clock page S is Set clock. The Tools page has its
; own keys (pn_tkey)
pn_key: lda KEYC
        and #$00FF
        cmp #$1B
        bne @k1
@cl:    CALL close_win
        rtl
@k1:    cmp #$15
        bne @k2
        jsr pn_next
        rtl
@k2:    cmp #$08
        bne @k3
        jsr pn_prev
        rtl
@k3:    ldx PNTAB
        cpx #4
        bne *+5
        jmp pn_tkey
        cmp #$0B
        bne @k4
        lda PNSEL
        beq @r
        dec PNSEL
        bra @mv
@k4:    cmp #$0A
        bne @k5
        lda PNSEL
        inc a
        cmp PNN
        bcs @r
        sta PNSEL
@mv:    lda PNTAB
        cmp #1
        bne @rd
        jsr pn_nopw
        stz PNMSG
        lda PNSEL               ; keep the row in sight
        cmp PNTOP
        bcs @m2
        sta PNTOP
@m2:    sec
        sbc #PN_VIS-1
        bmi @rd
        cmp PNTOP
        bcc @rd
        sta PNTOP
@rd:    CALL redraw_win
@r:     rtl
@k5:    ldx PNCARD
        bne @k6
        ldx PNTAB
        cpx #1
        beq @wf
@k6:    cmp #$0D
        bne @k7
        CALL close_win
        rtl
@k7:    ldx PNCARD
        bne @k9
        and #$00DF              ; R: Refresh. S on the Clock page: Set clock
        cmp #'R'
        bne @k8
        jsr pn_refresh
        rtl
@k8:    cmp #'S'
        bne @k9
        ldx PNTAB
        cpx #3
        bne @k9
        jsr pn_setclk
@k9:    rtl
@wf:    cmp #$0D
        bne @w1
        jsr pn_join
        rtl
@w1:    sta PNK
        ldy #PN_PSK
        jsr pn_rd
        sta PNQ
        lda PNK
        cmp #$7F
        bne @w2
        lda PNQ
        beq @r
        dec a
        ldy #PN_PSK
        jsr pn_wr
        bra @rd
@w2:    cmp #$20
        bcc @r
        cmp #$7F
        bcs @r
        lda PNQ
        cmp #63
        bcs @r
        inc a
        ldy #PN_PSK
        jsr pn_wr
        lda PNQ
        clc
        adc #PN_PSK+1
        tay
        lda PNK
        jsr pn_wr
        CALL redraw_win
        rtl

; ---------- the gear (cogsicon.py, 15 x 15; $10 = see through) ----------
pn_gear:
        .byte $10,$10,$10,$10,$10,$10,$00,$00,$00,$10,$10,$10,$10,$10,$10
        .byte $10,$10,$10,$00,$10,$10,$00,$0F,$00,$10,$10,$00,$10,$10,$10
        .byte $10,$10,$00,$0F,$00,$10,$00,$0E,$00,$10,$00,$0E,$00,$10,$10
        .byte $10,$00,$0F,$0E,$0E,$00,$0E,$0E,$0E,$00,$0E,$0E,$01,$00,$10
        .byte $10,$10,$00,$0F,$0E,$0E,$0E,$0E,$0E,$0E,$0E,$0E,$00,$10,$10
        .byte $10,$10,$10,$00,$0F,$0E,$0B,$0F,$04,$0E,$01,$00,$10,$10,$10
        .byte $00,$00,$00,$0F,$0E,$0B,$0B,$0F,$04,$04,$0E,$01,$00,$00,$00
        .byte $00,$0F,$0E,$0E,$0E,$0F,$0F,$0F,$0F,$0F,$0E,$0E,$01,$01,$00
        .byte $00,$00,$00,$0F,$0E,$04,$04,$0F,$04,$04,$0E,$01,$00,$00,$00
        .byte $10,$10,$10,$00,$0E,$0E,$04,$0F,$04,$0E,$01,$00,$10,$10,$10
        .byte $10,$10,$00,$0E,$0E,$0E,$0E,$0E,$0E,$0E,$01,$01,$00,$10,$10
        .byte $10,$00,$0E,$0E,$01,$00,$01,$01,$01,$00,$01,$01,$01,$00,$10
        .byte $10,$10,$00,$0E,$00,$10,$00,$01,$00,$10,$00,$01,$00,$10,$10
        .byte $10,$10,$10,$00,$10,$10,$00,$01,$00,$10,$10,$00,$10,$10,$10
        .byte $10,$10,$10,$10,$10,$10,$00,$00,$00,$10,$10,$10,$10,$10,$10
        .byte 0

; ---------- texts (German, then _en; $80 ae, $81 oe, $82 ue, $86 sz) ----------
        PSTR pn_ttl, "CoGS-Karte"
        PSTR pn_ttl_en, "CoGS Card"
        PSTR pn_cpn, "CoGS"
        PSTR pn_obj, "8 Objekt(e)"
        PSTR pn_obj_en, "8 object(s)"
        PSTR pn_noc, "Keine CoGS-Karte gefunden."
        PSTR pn_noc_en, "No CoGS card found."
        PSTR pn_oth, "Das Netz l", $80, "uft ", $82, "ber eine andere Karte."
        PSTR pn_oth_en, "The network is running on another card."
        PSTR pn_t0, "Status"
        PSTR pn_t0_en, "Status"
        PSTR pn_t1, "WLAN"
        PSTR pn_t1_en, "Wi-Fi"
        PSTR pn_t2, "Laufwerke"
        PSTR pn_t2_en, "Drives"
        PSTR pn_t3, "Uhr"
        PSTR pn_t3_en, "Clock"
        PSTR pn_t4, "Tools"
        PSTR pn_t4_en, "Tools"
        PSTR pn_brun, "Start"
        PSTR pn_brun_en, "Run"
        PSTR pn_l_host, "Host:"
        PSTR pn_l_host_en, "Host:"
        PSTR pn_tl0, "Ping"
        PSTR pn_tl1, "Trace"
        PSTR pn_tl2, "DNS"
        PSTR pn_tl3, "Port"
        PSTR pn_tl4, "IP"
        PSTR pn_tl4_en, "My IP"
        PSTR pn_tl5, "Test"
        PSTR pn_thint, "Rechner eingeben, dann ein Werkzeug w", $80, "hlen."
        PSTR pn_thint_en, "Type a host, then pick a tool."
        PSTR pn_thin2, "Port: Rechner und Port, z. B. a2cogs.com 443"
        PSTR pn_thin2_en, "Port: host and port, like a2cogs.com 443"
        PSTR pn_bok, "OK"
        PSTR pn_brf, "Neu laden"
        PSTR pn_brf_en, "Refresh"
        PSTR pn_bsc, "Suchen"
        PSTR pn_bsc_en, "Scan"
        PSTR pn_bcn, "Verbinden"
        PSTR pn_bcn_en, "Connect"
        PSTR pn_bcl, "Uhr stellen"
        PSTR pn_bcl_en, "Set clock"
        PSTR pn_l_card, "Karte:"
        PSTR pn_l_card_en, "Card:"
        PSTR pn_s_slot, "CoGS, Slot "
        PSTR pn_s_slot_en, "CoGS, slot "
        PSTR pn_s_fw, ", Firmware "
        PSTR pn_s_fw_en, ", firmware "
        PSTR pn_l_net, "Netz:"
        PSTR pn_l_net_en, "Network:"
        PSTR pn_s_up, "Verbunden"
        PSTR pn_s_up_en, "Connected"
        PSTR pn_s_join, "Verbinde..."
        PSTR pn_s_join_en, "Joining..."
        PSTR pn_s_down, "Nicht verbunden"
        PSTR pn_s_down_en, "Not connected"
        PSTR pn_l_wifi, "WLAN:"
        PSTR pn_l_wifi_en, "Wi-Fi:"
        PSTR pn_l_sig, "Signal:"
        PSTR pn_l_sig_en, "Signal:"
        PSTR pn_s_dbm, " dBm"
        PSTR pn_l_ip, "IP-Adresse:"
        PSTR pn_l_ip_en, "IP address:"
        PSTR pn_l_mask, "Subnetzmaske:"
        PSTR pn_l_mask_en, "Subnet mask:"
        PSTR pn_l_gw, "Gateway:"
        PSTR pn_l_gw_en, "Gateway:"
        PSTR pn_l_dns, "DNS-Server:"
        PSTR pn_l_dns_en, "DNS servers:"
        PSTR pn_l_mac, "MAC-Adresse:"
        PSTR pn_l_mac_en, "MAC address:"
        PSTR pn_l_mem, "Speicher:"
        PSTR pn_l_mem_en, "Memory:"
        PSTR pn_s_kb, " KB frei"
        PSTR pn_s_kb_en, " KB free"
        PSTR pn_l_conn, "Verbunden mit:"
        PSTR pn_l_conn_en, "Connected to:"
        PSTR pn_s_none, "(kein Netz)"
        PSTR pn_s_none_en, "(no network)"
        PSTR pn_l_pw, "Kennwort:"
        PSTR pn_l_pw_en, "Password:"
        PSTR pn_l_show, "Zeigen"
        PSTR pn_l_show_en, "Show"
        PSTR pn_s_empty, "(leer)"
        PSTR pn_s_empty_en, "(empty)"
        PSTR pn_s_dots, "..."
        PSTR pn_l_cclk, "Uhr der Karte:"
        PSTR pn_l_cclk_en, "Card clock:"
        PSTR pn_l_gclk, "Uhr des IIgs:"
        PSTR pn_l_gclk_en, "IIgs clock:"
        PSTR pn_l_auto, "Beim Start stellen:"
        PSTR pn_l_auto_en, "Set at startup:"
        PSTR pn_s_yes, "Ja"
        PSTR pn_s_yes_en, "Yes"
        PSTR pn_s_no, "Nein"
        PSTR pn_s_no_en, "No"
        PSTR pn_s_notime, "(noch keine Uhrzeit)"
        PSTR pn_s_notime_en, "(no time yet)"
        PSTR pn_n1, "Die Karte holt die Zeit aus dem Netz."
        PSTR pn_n1_en, "The card gets the time from the network."
        PSTR pn_n2, "Die Zeitzone steht in ihren Einstellungen."
        PSTR pn_n2_en, "The time zone is in the card's settings."
pn_msgs: .addr pn_m1, pn_m2, pn_m3, pn_m4, pn_m5, pn_m6, pn_m7, pn_m8, pn_m9, pn_m10, pn_m11, pn_m12
pn_msge: .addr pn_m1_en, pn_m2_en, pn_m3_en, pn_m4_en, pn_m5_en, pn_m6_en, pn_m7_en, pn_m8_en, pn_m9_en, pn_m10_en, pn_m11_en, pn_m12_en
        PSTR pn_m1, "Suche Netze..."
        PSTR pn_m1_en, "Looking for networks..."
        PSTR pn_m2, "Verbinde..."
        PSTR pn_m2_en, "Connecting..."
        PSTR pn_m3, "Verbunden. Die Karte merkt sich das Netz."
        PSTR pn_m3_en, "Connected. The card keeps this network."
        PSTR pn_m4, "Keine Verbindung. Stimmt das Kennwort?"
        PSTR pn_m4_en, "Could not connect. Is the password right?"
        PSTR pn_m5, "Die Karte antwortet nicht."
        PSTR pn_m5_en, "The card did not answer."
        PSTR pn_m6, "Verbunden, aber nicht gespeichert."
        PSTR pn_m6_en, "Connected, but the card could not save it."
        PSTR pn_m7, "Keine Netze gefunden."
        PSTR pn_m7_en, "No networks found."
        PSTR pn_m8, "Die Uhr des IIgs ist gestellt."
        PSTR pn_m8_en, "The IIgs clock is set."
        PSTR pn_m9, "Die Karte hat noch keine Uhrzeit."
        PSTR pn_m9_en, "The card has no time yet."
        PSTR pn_m10, "Die Karte sucht gerade. Bitte noch einmal."
        PSTR pn_m10_en, "The card is busy scanning. Try again."
        PSTR pn_m11, "Das kann diese Firmware noch nicht."
        PSTR pn_m11_en, "This firmware does not have that yet."
        PSTR pn_m12, "Bitte zuerst das Kennwort eingeben."
        PSTR pn_m12_en, "Type the password first."
