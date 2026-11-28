; ================================================================
; CoGS fork: CoGS Web pages in the Internet window (part of x4.s)
;
; With a CoGS card in the machine, an http or https page is laid out and
; drawn by the card's engine (the one CoGS Web uses: style sheets, JPEG,
; PNG and GIF pictures, HTTPS on the card) and shown in Marc's browser
; window. Everything else the window does is Marc's as it was: about:
; pages, gopher, telnet, IRC, FTP, the address line, favorites, history,
; and every page on a machine with another card or none.
;
; The engine is asked as CoGS Web asks it (cogs-web/gs/rows.h): a GET
; through the card's byte stream, "card:/e/go?t=240&c=10&h=240&w=...&u=...",
; answered with finished rows of a 306 x 240 page, a byte a pixel. Each
; row is turned into the desktop's 16 colors as it comes (cwpair.py) and
; kept in a bank of its own, 153 bytes a row. The window shows as many of
; the 240 rows as it has room for; moving inside them asks the card for
; nothing, and at their edge the engine is asked for more lines.
;
; The page's width. w= is how many dots of the page the window shows. An
; engine that takes it (c=10 in rows.h) lays the page out that wide and
; says so in its CWR_INFO, which is then 20 bytes and has the width in
; it (v_cap, v_pw): the window is left the size it is, and when its
; width changes the page is asked for again at the new one, from the
; line the window started at (xf_cw_idle, cw_again). An engine that does
; not (firmware up to 1.50) sends the 16 bytes it always has and a page
; 306 wide: a window narrower than the screen is made as large as it
; goes, and narrower than that it shows the middle of the page.
;
; Two kinds of code here. Marc's convention (the data bank is the main
; bank) holds for everything that draws or touches the browser: cw_ and
; xf_cw_. The parser and the card traffic (ce_, cj_, op_) run with this
; bank as the data bank, and their variables (v_) are in this bank, so
; the main bank gives up no room. OWN / MAINB / ENDB switch.
; ================================================================
CWROWS  = 240                   ; rows of the engine's screen
CWRB    = 153                   ; bytes of a kept row (306 pixels)
CWPW    = 306                   ; the page's width
CWBARW  = 6                     ; our scroll bar
CWLABW  = 50                    ; the words at the right of the status line
CWLABR  = 8                     ; room at their right for the window's size grip (geom.s:
                                ; three dots, the top one 9 dots from the edge)

.macro OWN                      ; the data bank is this one
        phb
        phk
        plb
.endmacro
.macro MAINB                    ; the data bank is the main one
        phb
        pei (MYBANK-1)
        plb
        plb
.endmacro
.macro ENDB
        plb
.endmacro

; ================================================================
; called from web.s (the data bank is the main one)
; ================================================================

; a page is about to load: the engine's is not up any more
xf_cw_off:
        OWN
        stz v_on
        stz v_ask
        stz v_st
        stz v_oldh
        ENDB
        rtl

; web_load, the network is up and the address is in WB_TURL. C=0: the card
; drew the page. C=1: not a page for the card, Marc's way goes on
xf_cw_load:
        lda NCARD
        cmp #NC_COGS
        beq *+5
        jmp @no
        lda USCH                ; http and https
        cmp #2
        bcc @sch
        beq *+5
        jmp @no
        jsr cw_ishome           ; and about:engine, the engine's own page
        bcc @sch
        jmp @no
@sch:   lda WPOST               ; (a form of one of Marc's pages)
        ora WSAVE               ; (Ctrl-S: the page's own bytes, to a file)
        ora UPDCHK              ; (about:update reads a file of Marc's)
        beq *+5
        jmp @no
        OWN
        lda v_once              ; (a file the engine offered: Marc's download)
        stz v_once
        eor #1
        and v_mode
        ENDB
        cmp #0
        bne *+5
        jmp @no
        lda USCH                ; a site that turns the engine away: Marc's
        cmp #2                  ; code fetches it (cw_oldhost)
        bcs @nold
        jsr cw_oldhost
        bcc @nold
        OWN
        lda #1
        sta v_oldh
        ENDB
        jmp @no
@nold:  jsr cw_mem
        bcc *+5
        jmp @no
        jsr cw_setup
        jsr cw_geo              ; (the width to ask for)
        OWN
        lda #cw_s_go
        jsr ce_rq
        ldy #WB_TURL+1          ; ("a" of about:engine, "h" of http)
        lda [PSRC],y
        and #$00FF
        cmp #'a'
        bne @web
        lda #cw_s_uhome
        jsr ce_rqs
        bra @asked
@web:   lda #cw_s_u
        jsr ce_rqs
        ldy #WB_TURL
        lda [PSRC],y
        and #$00FF
        sta v_t
        iny
        jsr ce_rqe
@asked: lda v_ovf               ; (an address too long to ask the card with)
        bne @no1
        stz v_off
        lda #1
        jsr ce_run
        bcs @bad
        lda v_save              ; a file, not a page
        stz v_save
        ENDB
        cmp #0
        bne @no
        ldx #WB_TURL            ; the page's address, as page_done has it
        ldy #WB_BASE
        jsr cw_bcp
        jsr cw_blank
        jsr cw_after
        OWN
        lda v_cap               ; the page is as wide as the window shows:
        ENDB                    ; the window stays the size it is
        cmp #0
        bne @fit
        jsr cw_fit
@fit:   clc
        rtl
@bad:   lda v_opened
        ENDB
        cmp #0                  ; (no engine in this card: Marc's way)
        beq @no
        jsr cw_blank            ; it stopped part way: an empty page, and why
        clc
        rtl
@no1:   ENDB
@no:    OWN
        stz v_st
        stz v_on
        ENDB
        sec
        rtl

; web_draw, after the page's own text
xf_cw_draw:
        jsr cw_label
        OWN
        lda v_st
        ENDB
        cmp #0
        beq @ns
        jsr cw_stdraw
@ns:    OWN
        lda v_on
        ENDB
        cmp #0
        beq @r
        jsr cw_geo
        OWN
        jsr ce_clamp
        ENDB
        jsr cw_blit
        jsr cw_bar
@r:     rtl

; web_click, on the page. C=1: taken
xf_cw_click:
        lda NCARD
        cmp #NC_COGS
        beq @c
@no:    clc
        rtl
@c:     jsr cw_labrect          ; the words at the right: who draws the pages
        CALL inrect
        bcc @n1
        OWN
        lda v_oldh              ; (this site's pages are Marc's either way)
        ENDB
        cmp #0
        beq @sw
        sec
        rtl
@sw:    OWN
        lda v_mode
        eor #1
        sta v_mode
        ENDB
        JSLF xf_web_reload
        sec
        rtl
@n1:    OWN
        lda v_on
        ENDB
        cmp #0
        beq @no
        jsr cw_geo
        jsr cw_unask            ; (a field that was being typed is left)
        jsr cw_barrect
        CALL inrect
        bcc @n2
        jsr cw_thumb
        CALL lmy
        sec
        sbc #WY+30
        cmp TMP
        bcc @pu
        sec
        sbc TMP
        cmp TMP2
        bcc @hd                 ; on the thumb
        OWN
        lda v_vh
        ENDB
        sec
        sbc #16
        bra @sc
@pu:    OWN
        lda v_vh
        ENDB
        eor #$FFFF
        clc
        adc #17                 ; 16 - rows
@sc:    jsr cw_scroll
@hd:    sec
        rtl
@n2:    lda #WX+6
        sta RX
        lda #WY+30
        sta RY
        OWN
        lda v_vw
        ldx v_vh
        ENDB
        sta RW
        stx RH
        CALL inrect
        bcs @in
        clc
        rtl
@in:    jsr cw_setup
        lda MX                  ; where on the engine's screen
        sec
        sbc DXO
        sec
        sbc #WX+6
        pha
        lda MY
        sec
        sbc DYO
        sec
        sbc #WY+30
        tax
        pla
        OWN
        clc
        adc v_xo
        sta v_cx
        txa
        clc
        adc v_off
        sta v_cy
        lda #cw_s_click
        jsr ce_rq
        lda #cw_s_x
        jsr ce_rqs
        lda v_cx
        jsr ce_rqn
        lda #cw_s_y
        jsr ce_rqs
        lda v_cy
        jsr ce_rqn
        lda #0
        jsr ce_run
        lda v_save
        stz v_save
        ENDB
        cmp #0
        bne @file
        jsr cw_after
        CALL redraw_top
        sec
        rtl
@file:  OWN                     ; a file to save: its address (the page about
        lda #1                  ; it is up) goes through Marc's download
        sta v_once
        stz v_st
        ENDB
        JSLF xf_web_reload
        sec
        rtl

; web_key, a key with the page (not the address line). C=1: taken
xf_cw_key:
        OWN
        lda v_on
        ENDB
        cmp #0
        beq @no
        jsr cw_geo
        lda KEYC
        cmp #$0A
        beq @dn
        cmp #$0B
        beq @up
        cmp #' '
        beq @pd
@no:    clc
        rtl
@dn:    lda #16
        bra @sc
@up:    lda #$FFF0
        bra @sc
@pd:    OWN
        lda v_vh
        ENDB
        sec
        sbc #16
@sc:    jsr cw_scroll
        sec
        rtl

; web_key, Return in the address line. C=1: the line was for a field of
; the page's form (the engine asked for it) and has gone to the card
xf_cw_ret:
        OWN
        lda v_ask
        ENDB
        cmp #0
        bne @go
        clc
        rtl
@go:    jsr cw_setup
        jsr cw_geo
        OWN
        stz v_ask
        lda #cw_s_set
        jsr ce_rq
        lda #cw_s_v
        jsr ce_rqs
        ldy #WB_URL
        lda [PSRC],y
        and #$00FF
        sta v_t
        iny
        jsr ce_rqe
        lda #0
        jsr ce_run
        ENDB
        stz ADRFOC
        stz ADRSEL
        ldx #v_url              ; the address is in its line again
        ldy #WB_URL
        lda #200
        jsr cw_cp
        jsr cw_after
        CALL redraw_top
        sec
        rtl

; once round the main loop (from xf_mine_tick, mines.s). The window's
; width is not the one the page was asked for at, and the engine takes
; a width: the page again at this one. Nothing while a menu is open
xf_cw_idle:
        OWN
        lda v_on
        and v_cap
        ENDB
        cmp #0
        beq @r
        lda WIN
        cmp #21
        bne @r
        lda MENU
        ora DROP
        ora SHUT
        ora NDAWAS
        bne @r
        lda NWIN
        beq @r
        jsr cw_geo
        OWN
        lda v_vw
        eor v_wask
        ENDB
        cmp #0
        beq @r
        CALL cur_hide
        jsr cw_again
        CALL redraw_top
        CALL cur_show
@r:     rtl

; the page in hand at the window's width, from the line the window
; starts at. The engine says where that line is on its new screen
cw_again:
        jsr cw_unask            ; (a field that was being typed is left)
        jsr cw_setup
        OWN
        lda #cw_s_again
        jsr ce_rq
        lda v_off
        beq @ny
        lda #cw_s_y
        jsr ce_rqs
        lda v_off
        jsr ce_rqn
@ny:    lda #0
        jsr ce_run
        bcs @e
        lda v_kept
        cmp #$FFFF
        beq @e
        cmp #5                  ; (its first line has the four rows above it)
        bcs @set
        lda #0
@set:   sta v_off
@e:     ENDB
        jmp cw_after

; ================================================================
; drawing and the browser's side (the data bank is the main one)
; ================================================================

; the bank the rows are kept in. C=1: no memory
cw_mem: OWN
        lda v_bk
        ENDB
        cmp #0
        beq @get
        clc
        rts
@get:   pha
        pha
        pea $0001               ; 64 KB
        pea $0000
        lda USERID
        pha
        pea $C018               ; fixed, locked, in one bank
        pea $0000
        pea $0000
        TOOL $0902              ; NewHandle
        pla
        sta HND
        pla
        sta HND+2
        bcs @fail
        ldy #2
        lda [HND],y
        and #$00FF
        OWN
        sta v_bk
        sep #$20
        sta ce_mvn_i+1
        sta ce_mvn_i+2
        sta ce_mvp_i+1
        sta ce_mvp_i+2
        rep #$20
        sta PDST+2              ; white all through
        stz PDST
        lda #$FFFF
        sta [PDST]
        ldx #0
        ldy #2
        lda #$FFFD
        jsr ce_mvn
        ENDB
        clc
        rts
@fail:  sec
        rts

; the browser's own page is empty
cw_blank:
        stz NLINES
        lda #WB_TXT
        sta TXTEND
        stz IMGN
        stz GIFON
        stz SBON
        stz PAGE
        stz MAXPG
        lda #$FFFF
        sta FFOC
        WS ws_ready
        sta STMSG
        stz STXK
        rts

; the text at X in the browser's bank (length byte first) to Y there
cw_bcp: lda NWB
        sta PSRC+2
        sta PDST+2
        stx PSRC
        sty PDST
        lda [PSRC]
        and #$00FF
        tay
        sep #$20
@l:     lda [PSRC],y
        sta [PDST],y
        dey
        cpy #$FFFF
        bne @l
        rep #$20
        stz PSRC
        rts

; before the card is talked to: its slot, and PSRC at the browser's bank
; about:engine is the engine's home page (it calls it about:home, which
; is a name of Marc's). With a CoGS card that pages may be
; asked of and CoGS Web switched on: C=0, and the load goes on as for a
; web address (the network is started, xf_cw_load asks the card). C=1:
; it is one of Marc's about: pages
xf_cw_home:
        jsr cw_ishome
        bcs @r
        OWN
        lda v_mode
        ENDB
        cmp #1
        bne @no
        JSLF xf_pn_card
        bcc @r
@no:    sec
@r:     rtl
; about:start. C=0: there is a CoGS card, PDST = its part of the start
; page (cwstart.inc, from mkwebstr.py); Marc's page goes on behind it from
; his lists. C=1: no CoGS card, his page as it is
xf_cw_stpg:
        JSLF xf_pn_card
        bcs @r
        lda #cw_p_de
        ldx LANG
        beq @d
        lda #cw_p_en
@d:     jsr cw_own
        clc
@r:     rtl
        .include "cwstart.inc"

; ---------- the gear of CoGS Web in the taskbar ----------
; With a CoGS card the gear is the first quick-launch picture, next to
; Start, and the seven of GS/OS95 stand QLW to the right (QLX in the main
; bank; the task buttons follow it in windows.s). With no card QLX is 0
; and the taskbar is Marc's. The card is looked for once
QLW = 12
xf_cw_qdraw:
        OWN
        ldx v_ql
        ENDB
        txa
        bne @k
        JSLF xf_cg_there        ; register reads only
        ldx #1
        bcs @s
        ldx #QLW+1
@s:     OWN
        stx v_ql
        ENDB
        txa
@k:     dec a
        sta QLX
        beq @r
        lda #49
        sta SX
        lda #189
        sta SY
        lda #i_mcweb
        sta SPR
        CALL blit4
        lda QLX
        sta DXO                 ; draw_taskbar0 puts it back to 0 behind the row
@r:     rtl
; A click in the taskbar's row. C=1: it was the gear, CoGS Web starts.
; C=0: A = MX less the gear's room, for the row of GS/OS95
xf_cw_qclick:
        lda QLX
        beq @n
        lda MX
        cmp #47
        bcc @n
        cmp #47+QLW
        bcs @n
        JSLF xf_cw_start
        sec
        rtl
@n:     lda MX
        sec
        sbc QLX
        clc
        rtl

; C=1: the host asked for (WB_HOST) is one that turns a present-day
; browser away. FrogFind and 68k.news answer the engine's User-Agent with
; "please come back on something older"; with Marc's they work, so his
; code fetches them. The name itself or anything under it
cw_oldhost:
        jsr cw_setup
        OWN
        ldx #0
@n:     lda cw_s_old,x          ; the next name's length
        and #$00FF
        beq @no
        sta v_t
        ldy #WB_HOST
        lda [PSRC],y
        and #$00FF
        sec
        sbc v_t
        bcc @next               ; (the host is shorter than the name)
        sta v_t2                ; characters in front of the name
        beq @cmp
        clc
        adc #WB_HOST            ; the one before it has to be a dot
        tay
        lda [PSRC],y
        and #$00FF
        cmp #'.'
        bne @next
@cmp:   lda v_t2
        clc
        adc #WB_HOST+1
        tay
        stx v_t3
        lda v_t
        sta v_m
@c:     inx
        lda [PSRC],y
        ora #$20
        eor cw_s_old,x
        and #$00FF
        bne @ne
        iny
        dec v_m
        bne @c
        ENDB
        sec
        rts
@ne:    ldx v_t3
@next:  txa
        sec
        adc v_t
        tax
        bra @n
@no:    ENDB
        clc
        rts
cw_s_old: .byte 12,"frogfind.com",8,"68k.news",0

; C=0: the address asked for (WB_TURL) is about:engine
cw_ishome:
        jsr cw_setup
        OWN
        ldy #WB_TURL
        ldx #0
@l:     lda [PSRC],y
        eor cw_s_home,x
        and #$00FF
        bne @no
        iny
        inx
        cpx #13
        bcc @l
        ENDB
        clc
        rts
@no:    ENDB
        sec
        rts

cw_setup:
        lda NWB
        sta PSRC+2
        stz PSRC
        stz NABORT              ; (an Esc from before is not this request's)
        lda NSLOTX
        OWN
        sta v_sx
        ENDB
        rts

; A = a request's kind (bit 0: a new page, bit 1: no words in the status
; line), the request is in v_req
cw_run: OWN
        jsr ce_run
        ENDB
        rts

; after an answer: the address and the title, the browser's own page
; empty, the window wide enough, a form's field into the address line
cw_after:
        OWN
        lda v_locn
        ENDB
        cmp #0
        beq @nl
        jsr cw_loc
@nl:    jsr cw_blank
        OWN
        lda #1
        sta v_on
        ENDB
        jsr cw_geo
        OWN
        jsr ce_clamp
        lda v_ask
        ENDB
        cmp #0
        beq @r
        ldx #v_askt             ; what the field has now, to type over
        ldy #WB_URL
        lda #100
        jsr cw_cp
        lda #1
        sta ADRFOC
        stz ADRSEL
        lda #$FFFF
        sta ADRCUR
@r:     rts

; the engine's address and title are the page's. A page that was up goes
; into Marc's history first, when this answer was not to an address typed
; or picked there (web_go has done it for those)
cw_loc: jsr cw_setup
        OWN
        lda v_go
        ENDB
        and #1
        bne @cp
        jsr cw_same             ; (the same address: a title, or a place on the page)
        bcc @cp
        JSLF xf_cw_hp
        OWN
        stz v_off
        ENDB
@cp:    ldx #v_url
        ldy #WB_URL
        lda #200
        jsr cw_cp
        ldx #v_url
        ldy #WB_BASE
        lda #200
        jsr cw_cp
        ldx #v_ttl
        ldy #WB_TITLE
        lda #62
        jmp cw_cp
; C=1: v_url is not the address in WB_BASE
cw_same:
        OWN
        ldy #WB_BASE
        ldx #0
        lda v_url
        and #$00FF
        sta v_c
        lda [PSRC],y
        and #$00FF
        cmp v_c
        bne @df
@l:     lda v_c
        beq @eq
        iny
        inx
        lda [PSRC],y
        eor v_url,x
        and #$00FF
        bne @df
        dec v_c
        bra @l
@eq:    ENDB
        clc
        rts
@df:    ENDB
        sec
        rts

; the text at X (this bank, length byte first), at most A characters of
; it, to Y in the browser's bank
cw_cp:  pha
        lda NWB
        sta PSRC+2
        stz PSRC
        pla
        OWN
        sta v_w
        stx LP
        lda (LP)
        and #$00FF
        cmp v_w
        bcc @k
        lda v_w
@k:     sta v_c
        sep #$20
        sta [PSRC],y
        rep #$20
@l:     lda v_c
        beq @d
        inc LP
        iny
        sep #$20
        lda (LP)
        sta [PSRC],y
        rep #$20
        dec v_c
        bra @l
@d:     ENDB
        rts

; the engine's page is 306 across: a window narrower than the screen is
; made as large as it goes (the button at its top right puts it back)
cw_fit: lda WIN
        cmp #21
        bne @r
        lda CW
        cmp #320
        bcs @r
        lda NWIN
        beq @r
        dec a
        CALL recaddr
        sta PB
        ldy #R_MAXI
        lda (PB),y
        bne @r
        CALL toggle_max
@r:     rts

; how much of the page the window shows: v_vw across (from v_xo of the
; page's v_pw), v_vh rows
cw_geo: lda CW
        sec
        sbc #12+CWBARW
        bpl @p
        lda #0
@p:     cmp #CWPW
        bcc @nar
        lda #CWPW
@nar:   and #$FFFE
        pha
        lda CH
        sec
        sbc #50
        bpl @hp
        lda #0
@hp:    cmp #CWROWS
        bcc @h
        lda #CWROWS
@h:     tax
        pla
        OWN
        sta v_vw
        stx v_vh
        lda v_pw                ; the middle of a page wider than the window
        sec
        sbc v_vw
        bcs @mid
        lda #0                  ; (a narrower one from its left: the paper is right of it)
@mid:   lsr
        and #$FFFE
        sta v_xo
        ENDB
        rts

; the kept rows onto the screen, inside the clip (KL..KR, KT..KB)
cw_blit:
        OWN
        lda v_bk
        sta LP+2
        lda v_vw
        sta W
        lda v_vh
        sta H
        lda v_xo
        sta COL
        lda v_off
        sta ROW
        ENDB
        lda #WX+6               ; the page's left edge, on an even dot
        clc
        adc DXO
        sta XS
        and #1
        beq @ev
        inc XS
        dec W
        dec W
@ev:    lda XS
        clc
        adc W
        sta XE
        lda XS                  ; the dots to draw: TMP up to TMP2
        bmi @kl
        cmp KL
        bcs @x0
@kl:    lda KL
@x0:    sta TMP
        lda XE
        bmi @none
        cmp KR
        bcc @x1
        lda KR
@x1:    cmp CLIPR
        bcc @x2
        lda CLIPR
@x2:    sta TMP2
        lda TMP
        cmp TMP2
        bcc @rows
@none:  rts
@rows:  lda #WY+30              ; the rows: BY up to BW of the window's
        clc
        adc DYO
        sta YC
        lda KT
        sec
        sbc YC
        bpl @r0
        lda #0
@r0:    sta BY
        lda KB
        sec
        sbc YC
        bmi @none
        cmp H
        bcc @r1
        lda H
@r1:    sta BW
        lda BY
        cmp BW
        bcs @none
        lda ROW                 ; LP = the first row's byte for dot TMP
        clc
        adc BY
        jsr cw_m153
        sta LP
        lda TMP
        sec
        sbc XS
        clc
        adc COL
        lsr
        clc
        adc LP
        sta LP
        lda TMP                 ; the screen's bytes: BX up to ROW, with half
        lsr                     ; a byte at an odd edge
        sta BX
        lda TMP
        and #1
        sta COL
        lda TMP2
        lsr
        sta ROW
        lda TMP2
        and #1
        sta H
        lda ROW
        sec
        sbc BX
        sec
        sbc COL
        sta W                   ; whole bytes between
        OWN
        sep #$20
        lda PTR+2
        sta cw_mv_i+1
        lda LP+2
        sta cw_mv_i+2
        rep #$20
        ENDB
@row:   lda YC
        clc
        adc BY
        asl
        tax
        lda linetab,x
        sta PTR
        lda COL
        beq @mid
        ldy BX
        sep #$20
        lda [LP]
        and #$0F
        sta BITS
        lda [PTR],y
        and #$F0
        ora BITS
        sta [PTR],y
        rep #$20
@mid:   lda W
        beq @rt
        bmi @rt
        lda LP
        clc
        adc COL
        tax
        lda PTR
        clc
        adc BX
        clc
        adc COL
        tay
        lda W
        dec a
        jsr cw_mv
@rt:    lda H
        beq @nx
        lda ROW
        sec
        sbc BX
        tay
        sep #$20
        lda [LP],y
        and #$F0
        sta BITS
        ldy ROW
        lda [PTR],y
        and #$0F
        ora BITS
        sta [PTR],y
        rep #$20
@nx:    lda LP
        clc
        adc #CWRB
        sta LP
        inc BY
        lda BY
        cmp BW
        bcs @e
        jmp @row
@e:     rts
cw_mv:  phb
cw_mv_i: .byte $54,$00,$00      ; mvn, to the screen's bank from the rows'
        plb
        rts

; A * 153 (A up to 240)
cw_m153:
        sta BH
        asl
        asl
        asl
        sta BITS                ; * 8
        asl
        clc
        adc BITS                ; * 24
        sta BITS
        lda BH
        xba
        lsr                     ; * 128
        clc
        adc BITS
        clc
        adc BH
        rts

; our scroll bar's place in the window
cw_barrect:
        lda CW
        clc
        adc #WX-6-CWBARW
        sta RX
        lda #WY+30
        sta RY
        lda #CWBARW
        sta RW
        lda CH
        sec
        sbc #50
        sta RH
        rts
; the thumb: TMP rows down the track, TMP2 rows long. What the engine
; says is in thousandths: how far down the page its screen is (v_place)
; and how much of the page its 240 rows are (v_span)
cw_thumb:
        OWN
        lda v_place
        sta BX
        lda v_span
        sta BY
        lda v_off
        sta BW
        lda v_vh
        sta BH
        ENDB
        lda BX
        cmp #$FFFF              ; the whole page is on the engine's screen
        beq @all
        lda BY
        beq @all
        cmp #1001
        bcc @s
@all:   lda #1000
        sta BY
        stz BX
@s:     lda #1000               ; how far down: place * (1000 - span) / 1000
        sec
        sbc BY
        lsr
        lsr
        tax
        lda BX
        lsr
        lsr
        CALL gmul
        ldx #62
        CALL gdiv
        sta TMP
        lda BY                  ; and the rows the window has moved inside it
        lsr
        lsr
        lsr
        tax
        lda BW
        CALL gmul
        ldx #30
        CALL gdiv
        clc
        adc TMP
        sta TMP
        lda BY                  ; how much of the page the window shows
        lsr
        lsr
        lsr
        tax
        lda BH
        CALL gmul
        ldx #30
        CALL gdiv
        sta TMP2
        lda TMP                 ; thousandths to rows of the track
        lsr
        lsr
        ldx BH
        CALL gmul
        ldx #250
        CALL gdiv
        sta TMP
        lda TMP2
        lsr
        lsr
        ldx BH
        CALL gmul
        ldx #250
        CALL gdiv
        cmp #6
        bcs @t
        lda #6
@t:     cmp BH
        bcc @t2
        lda BH
@t2:    sta TMP2
        lda TMP
        clc
        adc TMP2
        cmp BH
        bcc @r
        beq @r
        lda BH
        sec
        sbc TMP2
        sta TMP
@r:     rts
cw_bar: jsr cw_barrect
        lda RH
        beq @r
        bmi @r
        lda #WHITE
        CALL setcolor
        CALL fillrect
        lda #1                  ; a line down its left
        sta RW
        lda #GRAY
        CALL setcolor
        CALL fillrect
        jsr cw_thumb
        lda TMP
        clc
        adc #WY+30
        sta RY
        lda TMP2
        sta RH
        lda CW
        clc
        adc #WX-6-CWBARW+1
        sta RX
        lda #CWBARW-1
        sta RW
        lda #GRAY
        CALL setcolor
        CALL fillrect
        lda #WHITE
        sta C1
        lda #DKGRAY
        sta C2
        CALL bevel
@r:     rts

; the words at the right of the status line: who draws the pages. A click
; there changes it and loads the page again
cw_labrect:
        lda CW
        clc
        adc #.loword(WX-6-CWLABR-CWLABW)
        sta RX
        lda CH
        clc
        adc #WY-14              ; (inside the status box: its top line is at WY-15)
        sta RY
        lda #CWLABW
        sta RW
        lda #8
        sta RH
        rts
cw_label:
        lda NCARD
        cmp #NC_COGS
        bne @r
        jsr cw_labrect
        lda #GRAY
        CALL setcolor
        CALL fillrect
        lda RX
        clc
        adc #2
        sta SX
        lda RY
        sta SY
        lda #BLACK
        CALL setcolor
        OWN
        lda v_oldh
        eor #1
        and v_mode
        ENDB
        cmp #0
        bne @on
        lda #cw_s_text
        bra @t
@on:    lda #cw_s_web
@t:     jsr cw_own
        JSLF xf_ui_s2
@r:     rts
; PDST = the text at A in this bank
cw_own: sta PDST
        phk
        phk
        pla
        and #$00FF
        sta PDST+2
        rts

; our words over Marc's in the status line
cw_stdraw:
        lda #WX+6
        sta RX
        lda CH
        clc
        adc #WY-14
        sta RY
        lda CW
        sec
        sbc #12
        ldx NCARD
        cpx #NC_COGS
        bne @w
        sec
        sbc #CWLABW+CWLABR
@w:     sta RW
        lda #8
        sta RH
        lda #GRAY
        CALL setcolor
        CALL fillrect
        lda #WX+8
        sta SX
        lda RY
        sta SY
        lda RX                  ; not over the words at the right
        clc
        adc RW
        clc
        adc DXO
        sta CLIPR
        lda #BLACK
        CALL setcolor
        lda #v_msg
        jsr cw_own
        JSLF xf_ui_s2
        lda #320
        sta CLIPR
        rts
; show the status line now (as st_show in web.s)
cw_stshow:
        lda WIN
        cmp #21
        bne @r
        lda NWIN
        beq @r
        dec a
        CALL recaddr
        sta PB
        ldy #R_X
        lda (PB),y
        clc
        adc #4
        sta KL
        ldy #R_W
        adc (PB),y
        sec
        sbc #8
        sta KR
        ldy #R_Y
        lda (PB),y
        ldy #R_H
        clc
        adc (PB),y
        sec
        sbc #16
        sta KT
        clc
        adc #12
        sta KB
        CALL redraw_rect
@r:     rts

; a field's typing was left: the address is in its line again
cw_unask:
        OWN
        lda v_ask
        stz v_ask
        ENDB
        cmp #0
        beq @r
        ldx #v_url
        ldy #WB_URL
        lda #200
        jsr cw_cp
        stz ADRFOC
        stz ADRSEL
        CALL redraw_win
@r:     rts

; move the window A rows down the page (up when A is negative)
cw_scroll:
        pha
        jsr cw_setup
        pla
        OWN
        jsr ce_scroll
        ENDB
        CALL redraw_cont
        rts

; ================================================================
; the engine's answers (the data bank is this one)
; ================================================================

; start a request: "card:/e/" + the words at A + the screen asked for
ce_rq:  pha
        stz v_rql
        stz v_ovf
        lda #cw_s_base
        jsr ce_rqs
        pla
        jsr ce_rqs
        lda #cw_s_scr
        jsr ce_rqs
        lda v_vw                ; the dots across the window shows
        sta v_wask
        jmp ce_rqn
; add the words at A (length byte first)
ce_rqs: sta LP
        lda (LP)
        and #$00FF
        sta v_t
        ldy #1
@l:     lda v_t
        beq @r
        lda (LP),y
        jsr ce_rqc
        iny
        dec v_t
        bra @l
@r:     rts
; add the character A
ce_rqc: ldx v_rql
        cpx #250
        bcs @ov
        sep #$20
        sta v_req,x
        rep #$20
        inc v_rql
        rts
@ov:    inc v_ovf
        rts
; add the number A
ce_rqn: sta v_t
        stz v_t2
        ldx #0
@d:     lda #'0'
        sta v_t3
@s:     lda v_t
        cmp ce_pow,x
        bcc @o
        sbc ce_pow,x
        sta v_t
        inc v_t3
        bra @s
@o:     lda v_t3
        cmp #'0'
        bne @w
        lda v_t2
        bne @w
        cpx #8
        bne @n                  ; (a zero in front)
@w:     lda v_t3
        phx
        jsr ce_rqc
        plx
        inc v_t2
@n:     inx
        inx
        cpx #10
        bcc @d
        rts
ce_pow: .word 10000,1000,100,10,1
; add v_t characters from [PSRC],y on, as an address carries them
ce_rqe: lda v_t
        beq @r
        lda [PSRC],y
        and #$00FF
        phy
        jsr ce_enc
        ply
        iny
        dec v_t
        bra ce_rqe
@r:     rts
ce_enc: sta v_t3
        cmp #'a'
        bcc @1
        cmp #'z'+1
        bcc @pl
@1:     cmp #'A'
        bcc @2
        cmp #'Z'+1
        bcc @pl
@2:     cmp #','                ; , - . / 0 to 9 : ;
        bcc @3
        cmp #';'+1
        bcc @pl
@3:     cmp #'='
        beq @pl
        cmp #'?'
        beq @pl
        cmp #'@'
        beq @pl
        cmp #'_'
        beq @pl
        cmp #'~'
        beq @pl
        lda #'%'
        jsr ce_rqc
        lda v_t3
        lsr
        lsr
        lsr
        lsr
        jsr @hx
        lda v_t3
        and #$000F
@hx:    cmp #10
        bcc @dg
        adc #6
@dg:    adc #'0'
@pl:    jmp ce_rqc

; the window's first row stays inside the 240
ce_clamp:
        lda #CWROWS
        sec
        sbc v_vh
        bpl @m
        lda #0
@m:     sta v_max
        lda v_place             ; the page's end is on the engine's screen: the
        cmp #1000               ; window stops 8 rows under the last row with
        bcc @c                  ; anything on it
        lda v_last
        clc
        adc #9
        sec
        sbc v_vh
        bpl @p
        lda #0
@p:     cmp v_max
        bcs @c
        sta v_max
@c:     lda v_off
        bmi @z
        cmp v_max
        bcc @r
        lda v_max
        sta v_off
@r:     rts
@z:     stz v_off
        rts

; the window A rows down (or up). Inside the 240 rows nothing is asked.
; Past them the engine moves its screen and the window keeps its place on
; the page: v_want is where the window's first row would be on the
; engine's screen, and a move of that screen takes its rows off. The
; engine moves by steps of three lines and draws its whole screen again
; for most moves, so it is asked for enough steps to leave room to go on.
; A step with a picture in it can be more rows than were wanted: the
; window then shows the new screen from its edge, which is further than
; was asked and leaves nothing out
ce_scroll:
        clc
        adc v_off
        sta v_want
        jsr ce_clamp
        stz v_it
        lda v_want
        bmi @up
        cmp v_max
        bcs *+5
        jmp @set
        bne *+5
        jmp @set
@dn:    lda v_place             ; the page's end is on the engine's screen
        cmp #1000
        bcs @top
        lda v_pic               ; a picture may be on the screen: a step can
        beq @dt                 ; be many rows, so one at a time
        lda #1
        bra @n2
@dt:    lda v_want              ; a step is 40 rows or so: steps for 7 rows
        asl                     ; in 10 of what is wanted
        asl
        asl
        clc
        adc v_want              ; * 9
        clc
        adc #256
        xba
        and #$00FF
        lsr                     ; / 512
        bne @n1
        inc a
@n1:    cmp #9
        bcc @n2
        lda #8
@n2:    ldx #'J'
        jsr ce_keyrq
        bcs @top
        jsr ce_moved
        beq @top
        bmi @top
        lda v_want
        sec
        sbc v_dy
        sta v_want
        bmi @zero
        cmp v_max
        bcc @set
        beq @set
        inc v_it
        lda v_it
        cmp #6
        bcc @dn
@top:   lda v_max
        bra @set
@up:    lda v_first             ; the page's start is
        beq @zero
        lda #1                  ; one step: what is above is not known
        ldx #'K'
        jsr ce_keyrq
        bcs @zero
        jsr ce_moved
        bpl @zero
        lda v_want
        sec
        sbc v_dy
        sta v_want
        bmi @more
        cmp v_max
        bcc @set
        bra @top
@more:  inc v_it
        lda v_it
        cmp #6
        bcc @up
@zero:  lda #0
@set:   sta v_off
        jmp ce_clamp            ; (the new screen may have the page's end on it)
; rows the engine's screen moved by in the last answer -> A (and v_dy),
; more than 0 for down the page. When it drew every row again it gave no
; number: the rows it had before are looked for among the new ones
ce_moved:
        lda v_dy
        bne @r
        lda v_nrow
        cmp #200
        bcc @r
        jsr ce_match
        bcc @s
        lda #CWROWS             ; not found: further than the rows go
        ldx v_kk
        cpx #'K'
        bne @s
        eor #$FFFF
        inc a
@s:     sta v_dy
@r:     lda v_dy
        rts
; every row has a sum of its bytes as the engine sent them (v_sum), and
; v_old is those sums from before the request. The move that puts the old
; rows on the new ones -> A, C=0: the one with the fewest rows that
; differ, the smallest of those. C=1: none with under five (a link the
; engine marked or a picture that came late may differ). At least 24 rows
; have to be there to compare, twelve of them with something on them
ce_match:
        stz v_xd
        lda #5
        sta v_xb                ; the fewest so far
@d:     stz v_xc
        stz v_xi
        ldx #8                  ; from row 4: the 4 above are not the page's
        lda v_xd
        asl
        clc
        adc #8
        tay
        lda v_kk
        cmp #'K'
        beq @u
@y:     cpy #CWROWS*2           ; down the page: new row y was old row y + d
        bcs @pass
        lda v_sum,x
        cmp v_old,y
        bne @diff
        cmp v_sum               ; (row 0 is empty: a row like it says nothing)
        beq @same
        inc v_xi
        bra @same
@diff:  inc v_xc
        lda v_xc
        cmp v_xb
        bcs @next
@same:  inx
        inx
        iny
        iny
        bra @y
@u:     cpy #CWROWS*2           ; up: new row y + d was old row y
        bcs @pass
        lda v_sum,y
        cmp v_old,x
        bne @udiff
        cmp v_sum
        beq @usame
        inc v_xi
        bra @usame
@udiff: inc v_xc
        lda v_xc
        cmp v_xb
        bcs @next
@usame: inx
        inx
        iny
        iny
        bra @u
@pass:  lda v_xi                ; twelve rows with something on them agree
        cmp #12
        bcc @next
        lda v_xc                ; fewer than any before
        sta v_xb
        lda v_xd
        sta v_xa
        lda v_xc
        beq @done
@next:  inc v_xd
        lda v_xd
        cmp #CWROWS-4-24+1
        bcs *+5
        jmp @d
        lda v_xb
        cmp #5
        bcc @done
        sec
        rts
@done:  lda v_xa
        ldx v_kk
        cpx #'K'
        bne @p
        eor #$FFFF
        inc a
@p:     clc
        rts
; key X, A times
ce_keyrq:
        sta v_kn
        stx v_kk
        ldx #CWROWS*2-2         ; the rows' sums as they are now
@k:     lda v_sum,x
        sta v_old,x
        dex
        dex
        bpl @k
        lda #cw_s_key
        jsr ce_rq
        lda #cw_s_k
        jsr ce_rqs
        lda v_kk
        jsr ce_rqn
        lda v_kn
        cmp #2
        bcc @run
        lda #cw_s_n
        jsr ce_rqs
        lda v_kn
        jsr ce_rqn
@run:   lda #2
; send the request in v_req and take the answer. A bit 0: a new page (the
; page's colors start again), bit 1: nothing in the status line. C=1: it
; failed; v_opened says whether the engine took the request at all
ce_run: sta v_go
        stz v_err
        stz v_end
        stz v_rn
        stz v_dy
        stz v_nrow
        stz v_ask
        stz v_locn
        stz v_opened
        stz v_wf
        stz v_keep
        stz v_save
        lda #$FFFF
        sta v_kept
        lda v_go
        and #2
        bne @o
        ldx #cw_s_load
        jsr ce_say
        lda #2
        sta v_st
        MAINB
        jsr cw_stshow
        ENDB
@o:     lda v_go
        and #1
        beq @o2
        jsr ce_pal0
@o2:    lda #2700
        sta v_tmo
        jsr cj_open
        bcc @opn
        jmp @fail
@opn:   lda #1
        sta v_opened
        jsr ce_t1               ; 'C' 'W' 'R' 1
        bcs @bad
        cmp #'C'
        bne @form
        jsr ce_t1
        bcs @bad
        cmp #'W'
        bne @form
        jsr ce_t1
        bcs @bad
        cmp #'R'
        bne @form
        jsr ce_t1
        bcs @bad
        cmp #1
        bne @form
        lda #5400
        sta v_tmo
@op:    jsr ce_t1
        bcs @bad
        cmp #$FF
        beq @done
        cmp #$0F
        bcs @form
        asl
        tax
        jsr (ce_ops,x)
        bcc @op
        bra @bad
@form:  lda #$E9
        sta v_err
@bad:   MAINB
        JSLF xf_cg_flush
        ENDB
        jsr cj_close
        bra @fail
@done:  lda v_rn                ; (nothing of this read is left in the card)
        beq @cl
        jsr cj_get
        bcs @cl
        dec v_rn
        bra @done
@cl:    jsr cj_close
        lda v_dy                ; the engine moves rows only when no picture is
        beq @cp                 ; on its screen before or after
        stz v_pic
        bra @ck
@cp:    lda v_nrow              ; every row drawn again: there may be one
        cmp #200
        bcc @ck
        lda #1
        sta v_pic
@ck:    ldx #CWROWS*2-2         ; the last row with anything on it: row 0 has
@lr:    lda v_sum,x             ; nothing, and a row like it has not either
        cmp v_sum
        bne @lf
        dex
        dex
        bne @lr
@lf:    txa
        lsr
        sta v_last
        lda v_keep              ; words the engine left stay in the status line
        sta v_st
        clc
        rts
@fail:  ldx #cw_s_stop
        lda v_err
        cmp #$E6
        beq @say
        ldx #cw_s_fail
@say:   jsr ce_say
        lda #1
        sta v_st
        sec
        rts
ce_ops: .addr op_bad, op_pal, op_rows, op_move, op_info, op_msg, op_ask, op_save
        .addr op_file, op_data, op_fend, op_loc, op_prog, op_leave, op_lut

; v_msg = the words at X
ce_say: stx LP
        lda (LP)
        and #$00FF
        tay
        sep #$20
@l:     lda (LP),y
        sta v_msg,y
        dey
        bpl @l
        rep #$20
        rts

; the next byte of the answer -> A. C=1: there is none (v_err)
ce_t1:  lda v_rn
        beq @more
@have:  dec v_rn
        ldx v_sx
        sep #$20
        lda f:CIO+C_STAT,x
        bpl @slow
        lda f:CIO+C_DATA,x
        rep #$20
        and #$00FF
        clc
        rts
@slow:  rep #$20
        jmp cj_get
@more:  jsr cj_more
        bcc @have
        rts
; the next two, low byte first
ce_t2:  jsr ce_t1
        bcs @r
        sta v_w
        jsr ce_t1
        bcs @r
        xba
        ora v_w
        clc
@r:     rts
; A bytes that are not kept
ce_skip:
        sta v_c
@l:     lda v_c
        beq @d
        jsr ce_t1
        bcs @r
        dec v_c
        bra @l
@d:     clc
@r:     rts
; A characters follow: the first Y of them to X, length byte first
ce_txt: sta v_c
        stx v_tp
        sty v_w
        cmp v_w
        bcc @k
        lda v_w
@k:     sep #$20
        sta a:0,x
        rep #$20
        stz v_tn
@l:     lda v_c
        beq @d
        jsr ce_t1
        bcs @r
        ldx v_tn
        cpx v_w
        bcs @n
        inc v_tn
        inc v_tp
        ldx v_tp
        sep #$20
        sta a:0,x
        rep #$20
@n:     dec v_c
        bra @l
@d:     clc
@r:     rts

op_bad: lda #$E9
        sta v_err
        sec
        rts
op_pal: lda #33                 ; (a 16-color screen's palette: not ours)
        jmp ce_skip
op_fend:
        lda #1
        jmp ce_skip
op_data:
        jsr ce_t2
        bcs op_r
        jmp ce_skip
op_file:
        lda #8
        bra op_named
op_save:
        lda #1                  ; a file to save: said when the answer ends
        sta v_save
        lda #10
        bra op_named
op_leave:
        lda #3
op_named:
        jsr ce_skip             ; A bytes, then a counted name
        bcs op_r
        jsr ce_t1
        bcs op_r
        jmp ce_skip
op_r:   rts

op_info:
        jsr ce_t1
        bcs @r
        sta v_c
        ldx #0
@l:     cpx v_c
        bcs @d
        phx
        jsr ce_t1
        plx
        bcs @r
        cpx #20
        bcs @n
        sep #$20
        sta v_inf,x
        rep #$20
@n:     inx
        bra @l
@d:     stz v_cap               ; 20 bytes: the engine takes w=, and this is
        lda #CWPW               ; the width the page is laid out at
        sta v_pw
        lda v_c
        cmp #20
        bcc @d1
        inc v_cap
        lda v_inf+18
        sta v_kept
        lda v_inf+16
        beq @d1                 ; (no page)
        cmp #CWPW+1
        bcs @d1
        sta v_pw
@d1:    lda v_inf+2
        sta v_first
        lda #$FFFF
        sta v_place
        stz v_span
        lda v_c
        cmp #14
        bcc @e
        lda v_inf+12
        sta v_place
        lda v_c
        cmp #16
        bcc @e
        lda v_inf+14
        sta v_span
@e:     clc
@r:     rts

op_msg: jsr ce_t1
        bcs @r
        ldx #v_msg
        ldy #60
        jsr ce_txt
        bcs @r
        lda #1
        sta v_keep
        clc
@r:     rts

op_prog:
        jsr ce_t1               ; (how far, in hundredths: not shown)
        bcs @r
        jsr ce_t1
        bcs @r
        cmp #0
        beq @ok
        ldx #v_msg
        ldy #60
        jsr ce_txt
        bcs @r
        lda v_go
        and #2
        bne @ok
        MAINB
        jsr cw_stshow
        ENDB
@ok:    clc
@r:     rts

op_ask: jsr ce_t1
        bcs @r
        sta v_askf
        jsr ce_t1
        bcs @r
        ldx #v_msg              ; what is asked for, in the status line
        ldy #44
        jsr ce_txt
        bcs @r
        jsr ce_t1
        bcs @r
        ldx #v_askt
        ldy #100
        jsr ce_txt
        bcs @r
        lda v_msg               ; "... (type it above, then Return)"
        and #$00FF
        tax
        beq @sp
        lda v_msg,x
        and #$00FF
        cmp #' '
        beq @nsp
@sp:    lda #' '
        sep #$20
        sta v_msg+1,x
        rep #$20
        inx
@nsp:   ldy #1
@a:     lda cw_s_ask,y
        sep #$20
        sta v_msg+1,x
        rep #$20
        inx
        iny
        cpy #cw_s_ask_e-cw_s_ask
        bcc @a
        txa
        sep #$20
        sta v_msg
        rep #$20
        lda #1
        sta v_ask
        sta v_keep
        clc
@r:     rts

op_loc: jsr ce_t1
        bcs @r
        sta v_locf
        jsr ce_t1
        bcs @r
        ldx #v_url
        ldy #200
        jsr ce_txt
        bcs @r
        jsr ce_t1
        bcs @r
        and #$007F
        ldx #v_ttl
        ldy #62
        jsr ce_txt
        bcs @r
        lda v_ttl               ; a title's letters past ASCII (a long dash,
        and #$00FF              ; an accent) are not in the title bar's font
        tax
        beq @t9
        sep #$20
@t1:    lda v_ttl,x
        bpl @t2
        lda #'-'
        sta v_ttl,x
@t2:    dex
        bne @t1
        rep #$20
@t9:    ldx #10                 ; the engine's about:home is about:engine here
@h:     lda v_url,x
        eor cw_s_ehome,x
        and #$00FF
        bne @nh
        dex
        bpl @h
        ldx #12
        sep #$20
@hc:    lda cw_s_home,x
        sta v_url,x
        dex
        bpl @hc
        rep #$20
@nh:    lda #1
        sta v_locn
        clc
@r:     rts

; a color of the page is another from here on: number, red, green, blue
op_lut: jsr ce_t1
        bcs @r
        sta v_ln
        jsr ce_t1
        bcs @r
        and #$00F0
        asl
        asl
        asl
        asl
        sta v_w
        jsr ce_t1
        bcs @r
        and #$00F0
        ora v_w
        sta v_w
        jsr ce_t1
        bcs @r
        lsr
        lsr
        lsr
        lsr
        ora v_w
        tax
        lda cw_rgbpair,x
        ldx v_ln
        jsr ce_pair
        clc
@r:     rts
; color X of the page is the two desktop colors in A's low byte
ce_pair:
        sep #$20
        pha
        and #$F0
        sta cw_hia,x
        lda 1,s
        and #$0F
        sta cw_lob,x
        asl
        asl
        asl
        asl
        sta cw_hib,x
        pla
        lsr
        lsr
        lsr
        lsr
        sta cw_loa,x
        rep #$20
        rts
; the colors a page starts with
ce_pal0:
        ldx #0
@l:     lda cw_pal0,x
        jsr ce_pair
        inx
        cpx #256
        bcc @l
        stz v_ph
        rts

; rows of the page. They come as halves, 160 bytes each: 2y is the left
; of the page's row y, 2y + 1 its right. A whole row is turned into the
; desktop's colors and kept when its right half is in
op_rows:
        jsr ce_t2
        bcc @row0
        rts
@row0:  sta v_y
@row:   jsr ce_t1
        bcc *+5
        jmp @r
        cmp #$FF
        bne *+5
        jmp @end
        sta v_n
        cmp #161
        bcs @bad
        jsr ce_t1               ; (the SCB means nothing on this page)
        bcs @r
        lda v_y
        and #1
        beq @h0
        lda #160
@h0:    sta v_hx
        lda v_n
        beq @same
        cmp #160
        beq @plain
        jsr ce_unpack
        bcs @r
        bra @have
@plain: ldx v_hx
        lda #160
        sta v_c
@pl:    phx
        jsr ce_t1
        plx
        bcs @r
        sep #$20
        sta v_raw,x
        rep #$20
        inx
        dec v_c
        bne @pl
        bra @have
@same:  ldx #158                ; no bytes: the same as the half before
        lda v_hx
        beq @cp0
@cp:    lda v_raw,x
        sta v_raw+160,x
        dex
        dex
        bpl @cp
        bra @have
@cp0:   lda v_raw+160,x
        sta v_raw,x
        dex
        dex
        bpl @cp0
@have:  lda v_y
        and #1
        beq @nx
        lda v_y
        lsr
        jsr ce_conv
        inc v_nrow
@nx:    inc v_y
        jmp @row
@end:   clc
@r:     rts
@bad:   lda #$E9
        sta v_err
        sec
        rts

; v_n bytes in the toolbox's PackBytes form -> 160 at v_raw + v_hx
ce_unpack:
        lda v_hx
        sta v_o
        clc
        adc #160
        sta v_oe
@nx:    lda v_n
        bne @go
        clc
        rts
@go:    jsr ce_t1
        bcc @f
        rts
@f:     dec v_n
        sta v_f
        and #$003F
        inc a
        sta v_c
        lda v_f
        and #$00C0
        beq @lit
        cmp #$0040
        beq @rep1
        cmp #$0080
        beq @rep4
        asl v_c                 ; the next byte, four times the count
        asl v_c
@rep1:  jsr ce_t1
        bcc *+3
        rts
        dec v_n
        ldx v_o
        ldy v_c
        sep #$20
@f1:    cpx v_oe
        bcs @f1e
        sta v_raw,x
        inx
        dey
        bne @f1
@f1e:   rep #$20
        stx v_o
        bra @nx
@lit:   jsr ce_t1
        bcc *+3
        rts
        dec v_n
        ldx v_o
        cpx v_oe
        bcs @l2
        sep #$20
        sta v_raw,x
        rep #$20
        inx
        stx v_o
@l2:    dec v_c
        bne @lit
        bra @nx
@rep4:  ldx #0                  ; the next four bytes, count times
@q:     phx
        jsr ce_t1
        plx
        bcs @r
        dec v_n
        sep #$20
        sta v_q,x
        rep #$20
        inx
        cpx #4
        bcc @q
        ldx v_o
@q1:    ldy #0
@q2:    cpx v_oe
        bcs @q3
        sep #$20
        lda v_q,y
        sta v_raw,x
        rep #$20
        inx
        iny
        cpy #4
        bcc @q2
        dec v_c
        bne @q1
@q3:    stx v_o
        jmp @nx
@r:     rts

; the row in v_raw is the page's row A: into the desktop's colors. Two
; desktop colors stand for one of the page's, laid as a checkerboard
ce_conv:
        cmp #CWROWS
        bcc @go
        rts
@go:    pha
        asl
        tay
        ldx #CWPW-2             ; the row's sum, for ce_match
        lda #0
@sm:    asl
        adc v_raw,x
        dex
        dex
        bpl @sm
        sta v_sum,y
        lda 1,s
        jsr ce_m153
        sta PDST
        lda v_bk
        sta PDST+2
        pla
        clc
        adc v_ph
        and #1
        bne @odd
        lda #0                  ; (the high byte stays 0 for tax)
        sep #$20
        ldy #0
@a:     lda v_raw,y
        tax
        lda cw_hia,x
        sta TMP
        lda v_raw+1,y
        tax
        lda cw_lob,x
        ora TMP
        sta [PDST]
        inc PDST
        bne @a1
        inc PDST+1
@a1:    iny
        iny
        cpy #CWPW
        bcc @a
        rep #$20
        rts
@odd:   lda #0
        sep #$20
        ldy #0
@b:     lda v_raw,y
        tax
        lda cw_hib,x
        sta TMP
        lda v_raw+1,y
        tax
        lda cw_loa,x
        ora TMP
        sta [PDST]
        inc PDST
        bne @b1
        inc PDST+1
@b1:    iny
        iny
        cpy #CWPW
        bcc @b
        rep #$20
        rts
; A * 153 (A up to 240)
ce_m153:
        sta v_m
        asl
        asl
        asl
        sta v_m2
        asl
        clc
        adc v_m2
        sta v_m2
        lda v_m
        xba
        lsr
        clc
        adc v_m2
        clc
        adc v_m
        rts

; rows top to bottom - 1 move up by dy (down when dy is negative). The
; numbers are in half rows
op_move:
        jsr ce_t2
        bcc @t
        rts
@t:     lsr
        sta v_mt
        jsr ce_t2
        bcc @b
        rts
@b:     lsr
        sta v_mb
        jsr ce_t2
        bcc @d
        rts
@d:     cmp #$8000
        ror
        sta v_md
        lda v_mb
        cmp #CWROWS+1
        bcc *+5
        jmp @bad
        lda v_mt
        cmp v_mb
        bcs @bad
        lda v_md
        beq @ok
        clc
        adc v_dy
        sta v_dy
        lda v_md                ; the checkerboard goes with the rows
        clc
        adc v_ph
        and #1
        sta v_ph
        lda v_md
        bmi @down
        lda v_mb                ; up: rows top + dy on, to top
        sec
        sbc v_mt
        sec
        sbc v_md
        beq @ok
        bmi @ok
        jsr ce_m153
        dec a
        sta v_mc
        lda v_mt
        jsr ce_m153
        sta v_w
        lda v_mt
        clc
        adc v_md
        jsr ce_m153
        tax
        ldy v_w
        lda v_mc
        jsr ce_mvn
        lda v_mb                ; and the rows' sums
        sec
        sbc v_mt
        sec
        sbc v_md
        sta v_c
        lda v_mt
        asl
        tay
        lda v_mt
        clc
        adc v_md
        asl
        tax
@su:    lda v_sum,x
        sta v_sum,y
        inx
        inx
        iny
        iny
        dec v_c
        bne @su
@ok:    clc
        rts
@bad:   lda #$E9
        sta v_err
        sec
        rts
@down:  eor #$FFFF
        inc a
        sta v_md                ; rows down
        lda v_mb
        sec
        sbc v_mt
        sec
        sbc v_md
        beq @ok
        bmi @ok
        sta v_c                 ; rows that move
        jsr ce_m153
        dec a
        sta v_mc
        lda v_mb
        jsr ce_m153
        dec a
        sta v_w                 ; the last byte they go to
        lda v_mt
        clc
        adc v_c
        jsr ce_m153
        dec a
        tax                     ; the last byte they come from
        ldy v_w
        lda v_mc
        jsr ce_mvp
        lda v_mb                ; and the rows' sums, from the last
        dec a
        asl
        tay
        lda v_mt
        clc
        adc v_c
        dec a
        asl
        tax
@sd:    lda v_sum,x
        sta v_sum,y
        dex
        dex
        dey
        dey
        dec v_c
        bne @sd
        clc
        rts
ce_mvn: phb
ce_mvn_i: .byte $54,$00,$00
        plb
        rts
ce_mvp: phb
ce_mvp_i: .byte $44,$00,$00
        plb
        rts

; ================================================================
; the card (the data bank is this one)
; ================================================================
; the byte A to the card
cj_put: pha
        ldx v_sx
        ldy #0
@w:     sep #$20
        lda f:CIO+C_STAT,x
        rep #$20
        and #$0040
        bne @ok
        dey
        bne @w
@ok:    pla
        sep #$20
        sta f:CIO+C_DATA,x
        rep #$20
        rts
; the card's next byte -> A. C=1: none within v_tmo ticks, or Esc (v_err)
cj_get: ldx v_sx
        sep #$20
        lda f:CIO+C_STAT,x
        bmi @rd
        rep #$20
        jsr cj_wait
        bcs @r
        ldx v_sx
        sep #$20
@rd:    lda f:CIO+C_DATA,x
        rep #$20
        and #$00FF
        clc
@r:     rts
cj_wait:
        MAINB
        JSLF xf_net_tick
        ENDB
        sta v_t0
@l:     ldy #300
@p:     ldx v_sx
        sep #$20
        lda f:CIO+C_STAT,x
        rep #$20
        and #$0080
        bne @ok
        dey
        bne @p
        MAINB
        JSLF xf_net_esc
        ENDB
        bcs @esc
        MAINB
        JSLF xf_net_tick
        ENDB
        sec
        sbc v_t0
        cmp v_tmo
        bcc @l
        lda #$E5
        bra @e
@esc:   lda #$E6
@e:     sta v_err
        sec
        rts
@ok:    clc
        rts
; a frame's first three bytes: the code A, X bytes follow
cj_hdr: phx
        jsr cj_put
        lda 1,s
        jsr cj_put
        pla
        xba
        jmp cj_put
; the answer to command v_op: v_fl bytes follow. Other frames are passed
; over; the card's ERROR frame ends it. C=1: none
cj_reply:
        jsr cj_get
        bcs @r
        sta v_fop
        jsr cj_get
        bcs @r
        sta v_fl
        jsr cj_get
        bcs @r
        xba
        ora v_fl
        sta v_fl
        lda v_op
        ora #$0080
        cmp v_fop
        beq @ok
@d:     lda v_fl
        beq @chk
        jsr cj_get
        bcs @r
        dec v_fl
        bra @d
@chk:   lda v_fop
        cmp #$93
        bne cj_reply
        lda #$E3
        sta v_err
        sec
        rts
@ok:    clc
@r:     rts
; the v_fl bytes of an answer: the first 16 to v_rb
cj_body:
        ldx #0
@l:     cpx v_fl
        bcs @d
        phx
        jsr cj_get
        plx
        bcs @r
        cpx #16
        bcs @n
        sep #$20
        sta v_rb,x
        rep #$20
@n:     inx
        bra @l
@d:     clc
@r:     rts
; STREAM_OPEN with the request in v_req: its length, the text, offset 0,
; and the bit that says the bytes are not sound. C=1: the card has no
; such stream (v_err)
cj_open:
        lda #$70
        sta v_op
        lda v_rql
        clc
        adc #6
        tax
        lda #$70
        jsr cj_hdr
        lda v_rql
        jsr cj_put
        ldx #0
@u:     cpx v_rql
        bcs @z
        phx
        lda v_req,x
        and #$00FF
        jsr cj_put
        plx
        inx
        bra @u
@z:     lda #0
        jsr cj_put
        lda #0
        jsr cj_put
        lda #0
        jsr cj_put
        lda #0
        jsr cj_put
        lda #4
        jsr cj_put
        jsr cj_reply
        bcs @r
        jsr cj_body
        bcs @r
        lda v_fl
        cmp #2
        bcc @no
        lda v_rb+1
        and #$00FF
        bne @no
        lda v_rb
        and #$00FF
        sta v_h
        clc
@r:     rts
@no:    lda #$E2
        sta v_err
        sec
        rts
; STREAM_CLOSE
cj_close:
        lda #180
        sta v_tmo
        lda #$72
        sta v_op
        ldx #1
        jsr cj_hdr
        lda v_h
        jsr cj_put
        jsr cj_reply
        bcs @r
        jsr cj_body
@r:     rts
; STREAM_READ: more of the answer is on its way from the card, v_rn
; bytes. The engine goes quiet while it fetches and converts, so a read
; with nothing in it is asked again. C=1: the answer stopped (v_err)
cj_more:
        lda v_end
        beq @ask
@part:  lda #$E7
        sta v_err
        sec
        rts
@ask:   lda #$71
        sta v_op
        ldx #3
        jsr cj_hdr
        lda v_h
        jsr cj_put
        lda #$00                ; up to 2048 bytes
        jsr cj_put
        lda #$08
        jsr cj_put
        jsr cj_reply
        bcs @r
        lda v_fl
        cmp #6
        bcc @part
        ldx #0                  ; handle, result, flags, -, length (2)
@h:     phx
        jsr cj_get
        plx
        bcs @r
        sep #$20
        sta v_rb,x
        rep #$20
        inx
        cpx #6
        bcc @h
        lda v_rb+1
        and #$00FF
        bne @part
        lda v_rb+2
        and #$0002
        sta v_end
        lda v_fl
        sec
        sbc #6
        cmp v_rb+4
        bcc @part
        lda v_rb+4
        sta v_rn
        beq @none
        stz v_wf
        clc
@r:     rts
@none:  lda v_end
        bne @part
        MAINB
        JSLF xf_net_esc
        ENDB
        bcs @esc
        MAINB
        JSLF xf_net_tick
        ENDB
        ldx v_wf
        bne @w
        sta v_w0
        inc v_wf
        jmp @ask
@w:     sec
        sbc v_w0
        cmp v_tmo
        bcs @late
        jmp @ask
@late:  lda #$E5
        bra @e
@esc:   lda #$E6
@e:     sta v_err
        sec
        rts

; ================================================================
; words and tables (this bank)
; ================================================================
cw_s_base: .byte .strlen("card:/e/"), "card:/e/"
cw_s_scr: .byte .strlen("?t=240&c=10&h=240&w="), "?t=240&c=10&h=240&w="
cw_s_again: .byte .strlen("again"), "again"
cw_s_go: .byte .strlen("go"), "go"
cw_s_key: .byte .strlen("key"), "key"
cw_s_click: .byte .strlen("click"), "click"
cw_s_set: .byte .strlen("set"), "set"
cw_s_u: .byte .strlen("&u="), "&u="
cw_s_k: .byte .strlen("&k="), "&k="
cw_s_n: .byte .strlen("&n="), "&n="
cw_s_x: .byte .strlen("&x="), "&x="
cw_s_y: .byte .strlen("&y="), "&y="
cw_s_v: .byte .strlen("&v="), "&v="
cw_s_web: .byte .strlen("CoGS Web"), "CoGS Web"
cw_s_home: .byte .strlen("about:engine"), "about:engine"   ; (about:home is Marc's)
cw_s_ehome: .byte .strlen("about:home"), "about:home"
cw_s_uhome: .byte .strlen("&u=about:home"), "&u=about:home"
cw_s_text: .byte .strlen("Text only"), "Text only"
cw_s_load: .byte .strlen("CoGS Web: asking the card"), "CoGS Web: asking the card"
cw_s_stop: .byte .strlen("Stopped."), "Stopped."
cw_s_fail: .byte .strlen("The card's engine did not answer."), "The card's engine did not answer."
cw_s_ask: .byte .strlen("(type it above, then Return)"), "(type it above, then Return)"
cw_s_ask_e:
        .include "cwpair.inc"

v_mode:   .word 1               ; 1: the card draws http and https pages
v_on:     .word 0               ; a page of the engine's is in the window
v_bk:     .word 0               ; the bank its rows are kept in
v_sx:     .word 0               ; the card's slot, times 16
v_h:      .word 0               ; the stream's handle
v_op:     .word 0
v_fop:    .word 0
v_fl:     .word 0
v_rn:     .word 0               ; bytes of the answer the card still has for this read
v_end:    .word 0
v_err:    .word 0
v_tmo:    .word 0
v_t0:     .word 0
v_w0:     .word 0
v_wf:     .word 0                 ; an empty read came, v_w0 is when
v_go:     .word 0
v_opened: .word 0
v_keep:   .word 0
v_st:     .word 0               ; our words are in the status line (2: while a page loads)
v_save:   .word 0
v_once:   .word 0               ; the next page is Marc's to fetch (a download)
v_oldh:   .word 0               ; this page is Marc's: its site turns the engine away
v_ql:     .word 0               ; taskbar gear: 0 not looked yet, else QLX+1
v_ovf:    .word 0
v_xd:     .word 0
v_xc:     .word 0
v_xb:     .word 0
v_xa:     .word 0
v_tp:     .word 0
v_tn:     .word 0
v_ask:    .word 0               ; the address line is a field of the page's form
v_askf:   .word 0
v_locn:   .word 0
v_locf:   .word 0
v_off:    .word 0               ; the first of the 240 rows the window shows
v_vh:     .word 0               ; rows the window shows
v_vw:     .word 0               ; and dots across
v_xo:     .word 0               ; from this dot of the page
v_pw:     .word CWPW            ; the width the page in the rows is laid out at
v_cap:    .word 0               ; the engine takes w= (its CWR_INFO said so)
v_wask:   .word 0               ; the width the last request asked for
v_kept:   .word $FFFF           ; cw_again: the row of the new screen the window's line is at
v_max:    .word 0
v_want:   .word 0
v_it:     .word 0
v_kn:     .word 0
v_kk:     .word 0
v_cx:     .word 0
v_cy:     .word 0
v_place:  .word $FFFF
v_span:   .word 0
v_first:  .word 0
v_ph:     .word 0               ; the checkerboard's phase
v_dy:     .word 0               ; rows the engine moved its screen in this answer
v_nrow:   .word 0
v_pic:    .word 1               ; a picture may be on the engine's screen
v_xi:     .word 0
v_last:   .word CWROWS-1        ; the last row of the engine's screen with anything on it
v_y:      .word 0
v_n:      .word 0
v_hx:     .word 0
v_o:      .word 0
v_oe:     .word 0
v_f:      .word 0
v_c:      .word 0
v_w:      .word 0
v_t:      .word 0
v_t2:     .word 0
v_t3:     .word 0
v_m:      .word 0
v_m2:     .word 0
v_mt:     .word 0
v_mb:     .word 0
v_md:     .word 0
v_mc:     .word 0
v_ln:     .word 0
v_rql:    .word 0
v_q:      .res 6
v_rb:     .res 18
v_inf:    .res 22
v_msg:    .res 96
v_url:    .res 204
v_ttl:    .res 66
v_askt:   .res 104
v_req:    .res 258
v_raw:    .res 324
v_sum:    .res CWROWS*2
v_old:    .res CWROWS*2
cw_hia:   .res 256
cw_lob:   .res 256
cw_hib:   .res 256
cw_loa:   .res 256
