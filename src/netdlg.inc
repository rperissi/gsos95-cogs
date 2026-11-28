; ================================================================
; GS/OS95: Dialog "Netzwerk" (Fensterart 22), Teil von net.s
;   Karte (Automatisch, Uthernet II, CoGS, FujiNet, Marinetti, WLAN-Modem),
;   Slot bzw. Modem-Anschluss, DHCP oder feste Adressen, Baudrate;
;   "Testen" startet die Karte und fragt DNS
; ================================================================
ND_FX = WX+112                  ; Eingabefelder
ND_FW = 100
ND_Y0 = WY+56                   ; erste Feldzeile, Abstand 14 (Feld 4 = Proxy)
ND_H  = WH+20                   ; Hoehe des Dialogs (windows.s: Fensterart 22)
ND_PF = 4                       ; Nummer des Proxy-Felds


        .pushseg
        .segment "BSS"
DSLOT:   .res 2
DDHCP:   .res 2
DCSEL:   .res 2                 ; gewaehlte Karte (NC_*, 0 = automatisch)
DMPORT:  .res 2                 ; Modem-Anschluss 1/2
DMBAUD:  .res 2                 ; Baudrate 0..4
DPRX:    .res 24                ; Proxy "rechner:port" (Laengenbyte + bis 21 Zeichen)
NDPY:    .res 2                 ; Y der -/+ Knoepfe
DFOC:    .res 2
DFLD:    .res 64                ; 4 Felder: Laengenbyte + 15 Zeichen
DSM1:    .res 2                 ; Meldungen (Adresse des Texts, 0 = keine)
DSM1X:   .res 2                 ; 1 = IP anhaengen, 2 = Slot anhaengen
DSM1D:   .res 2                 ; 1 = "(DHCP)", 2 = "(fest)"
DSM2:    .res 2
DSM2X:   .res 2
DSIP1:   .res 4
DSIP2:   .res 4
DI:      .res 2
DY:      .res 2
DRT:     .res 2
        .popseg

; Zeichenketten (webstr.inc) liegen in der Bank des Browsers (XCODE2), Bank in STRBK


; Adressfelder benutzt (automatisch oder Uthernet II)? C=1 ja
nd_adr: jsr nd_cogs             ; (CoGS fork: the card's own page has them too)
        bcc @n
        clc
        rts
@n:     lda DCSEL
        cmp #NC_W5100+1
        rts
; Name der Karte A (0..5) -> Text (diese Bank: STRBK)
nd_cname:
        asl
        tax
        lda nd_cn,x
        ldy LANG
        beq @r
        lda nd_cn_en,x
@r:     rts
; Baudrate DMBAUD -> A
nd_baud:
        lda DMBAUD
        asl
        tax
        lda nd_bd,x
        rts

; Feld A (0..3): Zeilen-Y -> A
nd_rowy:
        asl
        sta DRT
        asl
        asl
        asl
        sec
        sbc DRT                 ; *14
        clc
        adc #ND_Y0
        rts

ndlg_init:
        jsr net_load
        ldx #22                 ; Proxy in das Feld
@px:    lda PROXP,x
        sta DPRX,x
        dex
        dex
        bpl @px
        lda DPRX
        and #$00FF
        cmp #22
        bcc @pk
        stz DPRX
@pk:
        lda NCSEL
        sta DCSEL
        lda MDPORT
        sta DMPORT
        lda MDBAUD
        sta DMBAUD
        lda NCSLOT
        sta DSLOT
        lda NDHCP
        sta DDHCP
        stz DFOC
        lda NDHCP
        beq @f
        lda #$FFFF              ; mit DHCP: kein Feld aktiv
        sta DFOC
@f:     stz DI
@l:     lda DI
        asl
        asl
        clc
        adc #NCFG
        tax
        jsr ip_text
        lda DI
        asl
        asl
        asl
        asl
        tax
        ldy #0
@c:     lda IPB,y
        sta DFLD,x
        inx
        iny
        cpy #16
        bcc @c
        inc DI
        lda DI
        cmp #4
        bcc @l
        stz DSM1
        stz DSM2
        lda NSTATE              ; schon verbunden: Adresse zeigen
        beq @r
        jsr nd_msgcard
@r:     stz DCUP                ; CoGS fork: a CoGS card has its own page
        jmp nd_page

; Meldung "Karte bereit, IP ..." aus NCUR
nd_msgcard:
        lda NCARD
        cmp #NC_FUJI
        bne @m1
        WS ws_fujiok
        bra @t
@m1:    cmp #NC_MODEM
        bne @m2
        WS ws_mdmok
@t:     sta DSM1
        stz DSM1X
        stz DSM1D
        rts
@m2:    cmp #NC_MARI
        bne @m3
        WS ws_mariok
        sta DSM1
        lda #1
        sta DSM1X
        stz DSM1D
        lda NCUR
        sta DSIP1
        lda NCUR+2
        sta DSIP1+2
        rts
@m3:    cmp #NC_COGS            ; CoGS: eigene Meldung, WLAN oder Kabel
        bne @w5
        WS ws_cogsok
        sta DSM1
        lda #1
        sta DSM1X
        lda NCUR
        sta DSIP1
        lda NCUR+2
        sta DSIP1+2
        lda #4
        ldx CGWIFI
        beq @k
        lda #3
@k:     sta DSM1D
        rts
@w5:    WS ws_cardok
        sta DSM1
        lda #1
        sta DSM1X
        lda NCUR
        sta DSIP1
        lda NCUR+2
        sta DSIP1+2
        lda #2
        ldx NDHOK
        beq @f
        lda #1
@f:     sta DSM1D
        rts

; ================================================================
; CoGS fork: the page for a CoGS card
; With CoGS picked, or Automatic and a CoGS card in the machine, the dialog
; shows the card's own address settings (its CARDCFG record, the one CoGS
; Config edits): the DHCP box, the four fields, and DNS 2 where the other
; pages have the proxy. With DHCP the fields are gray and hold what the
; card has now (NETINFO). OK and Test write the record to the card when it
; is not the one read; the card applies it at once. The slot is the one the
; card was found in and has no - and +.
; ================================================================
        .pushseg
        .segment "BSS"
DCG:     .res 2                 ; 1 = a CoGS card answered and this is its page
DCUP:    .res 2                 ; 1 = the four fields hold the card's addresses
DCDH:    .res 2                 ; the card's DHCP box
DC2:     .res 16                ; DNS 2 (length + up to 15)
DCREC:   .res 22                ; the card's record as read (cogs_cardcfg, commands.h)
DCSSID:  .res 22                ; the network's name (length + up to 21); empty: wired
DCCUR:   .res 20                ; what the card has now: IP, mask, gateway, DNS 1, DNS 2
        .popseg
DCNEW   = CGBUF                 ; the record to write, while nd_cgapply builds it

; C=1: the CoGS page is up
nd_cogs:
        lda DCG
        beq @no
        lda DCSEL
        beq @yes
        cmp #NC_COGS
        beq @yes
@no:    clc
        rts
@yes:   sec
        rts
; the DHCP box of the page that is up -> A (and Z)
nd_dh:  jsr nd_cogs
        bcs @c
        lda DDHCP
        rts
@c:     lda DCDH
        rts
nd_dhtog:
        jsr nd_cogs
        bcs @c
        lda DDHCP
        eor #1
        sta DDHCP
        rts
@c:     lda DCDH
        eor #1
        sta DCDH
        bne @on
        stz DFOC                ; off: the fixed addresses the card has stored, if any
        lda DCREC+1
        ora DCREC+3
        beq @r
        lda #DCREC+1
        jsr nd_f4
        ldx #DCREC+17
        jmp nd_fdns2
@on:    lda #$FFFF              ; on: what the card has now, and no cursor
        sta DFOC
        lda #DCCUR
        jsr nd_f4
        ldx #DCCUR+16
        jmp nd_fdns2
@r:     rts
; C=1: the CoGS page with DHCP, its fields are only shown
nd_lock:
        jsr nd_cogs
        bcc @r
        lda DCDH
        bne @r                  ; (C is still 1)
        clc
@r:     rts

; after the dialog opens and after another card is picked: whose page is it?
nd_page:
        stz DCG
        lda DCSEL
        beq @cg
        cmp #NC_COGS
        bne @std
@cg:    jsr nd_cgload
        bcs @std
        lda #1
        sta DCUP
        WS ws_cgslot            ; "CoGS card in slot n (Wi-Fi)"
        sta DSM1
        lda #2
        sta DSM1X
        lda DCSSID
        and #$00FF
        tax
        lda #4
        cpx #0
        beq @w
        lda #3
@w:     sta DSM1D
        stz DSM2
        lda #0
        ldx DCDH
        beq @f
        lda #$FFFF              ; with DHCP no field has the cursor
@f:     sta DFOC
        rts
@std:   lda DCUP                ; back from the card's page: the saved addresses again
        beq @r
        stz DCUP
        lda #NCFG
        jsr nd_f4
@r:     rts

; the four fields = the four addresses at A (main bank)
nd_f4:  sta DY
        stz DI
@l:     lda DI
        asl
        asl
        clc
        adc DY
        tax
        jsr ip_text
        lda DI
        asl
        asl
        asl
        asl
        tax
        ldy #0
        sep #$20
        .a8
@c:     lda IPB,y
        sta DFLD,x
        inx
        iny
        cpy #16
        bcc @c
        rep #$20
        .a16
        inc DI
        lda DI
        cmp #4
        bcc @l
        rts
; DNS 2 = the address at X; 0.0.0.0 is an empty field
nd_fdns2:
        lda a:0,x
        ora a:2,x
        bne @t
        stz DC2
        rts
@t:     jsr ip_text
        ldx #14
@c:     lda IPB,x
        sta DC2,x
        dex
        dex
        bpl @c
        rts

; Read the card: its record and what it has now. C=0: DCG = 1 and the fields
; are filled. C=1: no CoGS card, the network runs on another card, or the
; card did not answer (firmware before 1.03 has no record)
nd_cgload:
        lda NSTATE
        beq @find
        lda NCARD
        cmp #NC_COGS
        beq @go
@no:    sec
        rts
@find:  jsr cg_find
        bcs @no
@go:    stz CXPN
        stz CXHOST
        stz CXRAW
        stz CXDST
        lda #300
        sta CXTMO
        lda #$68                ; CARDCFG_GET -> result, record
        sta CXOP
        jsr cg_flush
        jsr cg_tool
        bcs @no
        lda CXLEN
        cmp #23
        bcc @no
        lda DSBUF_
        and #$00FF
        bne @no
        ldx #20
@r1:    lda DSBUF_+1,x
        sta DCREC,x
        dex
        dex
        bpl @r1
        lda #$08                ; NETINFO
        sta CXOP
        jsr cg_flush
        jsr cg_tool
        bcs @no
        lda DSBUF_+28           ; the network's name
        and #$00FF
        cmp #22
        bcc @s0
        lda #21
@s0:    sta DCSSID
        ldx #18
@cu:    lda DSBUF_+1,x
        sta DCCUR,x
        dex
        dex
        bpl @cu
        lda DCSSID
        tax
        beq @s9
@s1:    lda DSBUF_+28,x
        and #$00FF
        cmp #$20
        bcc @sq
        cmp #$7F
        bcc @sk
@sq:    lda #'?'
@sk:    sep #$20
        .a8
        sta DCSSID,x
        rep #$20
        .a16
        dex
        bne @s1
@s9:    lda DCREC
        and #$00FF
        beq @dh
        stz DCDH                ; a fixed address: the record's own
        lda #DCREC+1
        jsr nd_f4
        ldx #DCREC+17
        bra @d2
@dh:    lda #1
        sta DCDH
        lda #DSBUF_+1           ; DHCP: what the card has now
        jsr nd_f4
        ldx #DSBUF_+17
@d2:    jsr nd_fdns2
        lda NCSLOT
        sta DSLOT
        lda #1
        sta DCG
        clc
        rts

; OK or Test on the CoGS page: the record goes to the card when it is not
; the one read. C=1 and a message: a field is not an address (DFOC = which),
; or the card did not take it
nd_cgapply:
        ldx #20
@c0:    lda DCREC,x
        sta DCNEW,x
        dex
        dex
        bpl @c0
        ldx #0
        lda DCDH
        bne @m
        inx
@m:     txa
        sep #$20
        .a8
        sta DCNEW               ; 0 DHCP, 1 a fixed address
        rep #$20
        .a16
        lda DCDH
        bne @cmp                ; DHCP: the fixed addresses stored stay as they are
        stz DI
@l:     lda DI
        asl
        asl
        asl
        asl
        clc
        adc #DFLD
        tax
        lda DI
        asl
        asl
        clc
        adc #DCNEW+1
        tay
        jsr nd_parse
        bcs @bad
        inc DI
        lda DI
        cmp #4
        bcc @l
        stz DCNEW+17
        stz DCNEW+19
        lda DC2
        and #$00FF
        beq @cmp                ; no second server
        ldx #DC2
        ldy #DCNEW+17
        jsr nd_parse
        bcc @cmp
@bad:   lda DI
        sta DFOC
        WS ws_badip
        jmp @msg
@cmp:   ldx #20
@c1:    lda DCNEW,x
        cmp DCREC,x
        bne @send
        dex
        dex
        bpl @c1
        clc                     ; nothing was changed
        rts
@send:  jsr net_mem
        bcs @fail
        jsr net_ptr
        ldy #WB_REQ
        ldx #0
        sep #$20
        .a8
@c2:    lda DCNEW,x
        sta [PSRC],y
        iny
        inx
        cpx #22
        bcc @c2
        rep #$20
        .a16
        stz CXPN
        stz CXHOST
        stz CXDST
        lda #22
        sta CXRAW
        lda #WB_REQ
        sta CXSRC
        lda #300
        sta CXTMO
        lda #$67                ; CARDCFG_SET -> result
        sta CXOP
        jsr cg_flush
        jsr cg_tool
        php
        stz CXRAW
        plp
        bcs @fail
        lda DSBUF_
        and #$00FF
        bne @fail
        jsr net_ptr             ; the card has it: it is the record now
        ldy #WB_REQ
        ldx #0
        sep #$20
        .a8
@c3:    lda [PSRC],y
        sta DCREC,x
        iny
        inx
        cpx #22
        bcc @c3
        rep #$20
        .a16
        clc
        rts
@fail:  WS ws_cgfail
@msg:   sta DSM1
        stz DSM1X
        stz DSM1D
        stz DSM2
        sec
        rts

; the fifth field: the proxy, or DNS 2 on the CoGS page
nd_f5:  jsr nd_cogs
        bcs @cg
        lda #BLACK
        CALL setcolor
        lda #DPRX
        jmp ui_strm
@cg:    lda #BLACK
        ldx DCDH
        beq @c
        lda #DKGRAY
@c:     CALL setcolor
        lda #DC2
        jmp ui_strm
; the second message line on the CoGS page: the network's name
nd_cgline:
        jsr nd_cogs
        bcc @r
        lda DCSSID
        and #$00FF
        beq @r
        WS ws_cgnet
        ldx #WX+10
        ldy #WY+140
        jsr nd_text
        lda #DCSSID
        jsr ui_strm
@r:     rts
; a key in DNS 2: digits and dots, Delete
nd_k2:  lda KEYC
        cmp #$7F
        beq @del
        cmp #$08
        beq @del
        cmp #'.'
        beq @add
        cmp #'0'
        bcc @r
        cmp #'9'+1
        bcs @r
@add:   lda DC2
        and #$00FF
        cmp #15
        bcs @r
        inc a
        sep #$20
        .a8
        sta DC2
        rep #$20
        .a16
        tax
        lda KEYC
        sep #$20
        .a8
        sta DC2,x
        rep #$20
        .a16
        bra @rd
@del:   lda DC2
        and #$00FF
        beq @r
        dec a
        sep #$20
        .a8
        sta DC2
        rep #$20
        .a16
@rd:    CALL redraw_win
@r:     rts

; ---------- Zeichnen ----------
; vertieftes weisses Feld RX,RY,RW,RH
nd_sunk:
        lda #WHITE
        CALL setcolor
        CALL fillrect
        lda #DKGRAY
        sta C1
        lda #WHITE
        sta C2
        CALL bevel
        inc RX
        inc RY
        dec RW
        dec RW
        dec RH
        dec RH
        lda #BLACK
        sta C1
        lda #GRAY
        sta C2
        CALL bevel
        dec RX
        dec RY
        inc RW
        inc RW
        inc RH
        inc RH
        rts
; Knopf RX,RY,RW,RH
nd_btn: lda #GRAY
        CALL setcolor
        CALL fillrect
        lda #WHITE
        sta C1
        lda #BLACK
        sta C2
        CALL bevel
        inc RX
        inc RY
        dec RW
        dec RW
        dec RH
        dec RH
        lda #GRAY
        sta C1
        lda #DKGRAY
        sta C2
        CALL bevel
        dec RX
        dec RY
        inc RW
        inc RW
        inc RH
        inc RH
        rts

; Text A (diese Bank) an X/Y in Farbe BLACK
nd_text:
        stx SX
        sty SY
        pha
        lda #BLACK
        CALL setcolor
        pla
        jmp ui_str

ndlg_draw:
        lda #WY+24
        sta NDPY
        WS ws_card               ; Karte: [Name] - +
        ldx #WX+10
        ldy #WY+27
        jsr nd_text
        lda #WX+44
        sta RX
        lda #WY+24
        sta RY
        lda #80
        sta RW
        lda #13
        sta RH
        jsr nd_sunk
        lda DCSEL
        jsr nd_cname
        ldx #WX+48
        ldy #WY+27
        jsr nd_text
        lda #WX+126
        jsr nd_pm
        lda #'-'
        CALL putch
        lda #WX+142
        jsr nd_pm
        lda #'+'
        CALL putch
        lda DCSEL               ; Slot (Uthernet II, CoGS, automatisch) / Port (Modem)
        cmp #NC_FUJI
        bne *+5
        jmp @row2
        cmp #NC_MARI
        bne *+5
        jmp @row2
        WS ws_slot2
        ldx DCSEL
        cpx #NC_MODEM
        bne @sl
        WS ws_port
@sl:    ldx #WX+162
        ldy #WY+27
        jsr nd_text
        lda #WX+184
        sta RX
        lda #WY+24
        sta RY
        lda #14
        sta RW
        lda #13
        sta RH
        jsr nd_sunk
        lda #WX+188
        sta SX
        lda #WY+27
        sta SY
        lda #BLACK
        CALL setcolor
        lda DSLOT
        ldx DCSEL
        cpx #NC_MODEM
        bne @sd
        lda DMPORT
@sd:    clc
        adc #'0'
        CALL putch
        jsr nd_cogs             ; the slot a CoGS card was found in is not picked
        bcs @row2
        lda #WX+200
        jsr nd_pm
        lda #'-'
        CALL putch
        lda #WX+216
        jsr nd_pm
        lda #'+'
        CALL putch
@row2:  lda DCSEL               ; zweite Zeile je nach Karte
        cmp #NC_MODEM
        bne @r2a
        jmp nd_drmdm
@r2a:   jsr nd_cogs             ; the CoGS page has the box and the fields
        bcc @r2b
        jmp @dh
@r2b:   lda DCSEL
        cmp #NC_COGS
        bcc @dh
        WS ws_adrcard
        ldx DCSEL
        cpx #NC_MARI
        bne @ac
        WS ws_adrmari
@ac:    ldx #WX+10
        ldy #WY+43
        jsr nd_text
        jmp nd_msgs
@dh:    ; Ankreuzfeld DHCP
        lda #WX+10
        sta RX
        lda #WY+42
        sta RY
        lda #11
        sta RW
        sta RH
        jsr nd_sunk
        jsr nd_dh
        beq @nx
        jsr nd_check
@nx:    WS ws_dhcp
        ldx #WX+26
        ldy #WY+43
        jsr nd_text
        ; Adressfelder
        stz DI
@f:     lda DI
        jsr nd_rowy
        sta DY
        lda DI
        asl
        tax
        lda nd_labs,x
        ldy LANG
        beq @de
        lda nd_labs_en,x
@de:    ldx #WX+10
        ldy DY
        iny
        iny
        iny
        jsr nd_text
        lda #ND_FX
        sta RX
        lda DY
        sta RY
        lda #ND_FW
        sta RW
        lda #13
        sta RH
        jsr nd_sunk
        lda #ND_FX+3
        sta SX
        lda DY
        clc
        adc #3
        sta SY
        jsr nd_dh               ; mit DHCP nur Ersatzwerte: grau
        tax
        lda #BLACK
        cpx #0
        beq @c
        lda #DKGRAY
@c:     CALL setcolor
        lda DI
        asl
        asl
        asl
        asl
        clc
        adc #DFLD
        jsr ui_strm
        lda DI
        cmp DFOC
        bne @nf
        lda SX                  ; Schreibmarke
        inc a
        sta RX
        lda DY
        clc
        adc #2
        sta RY
        lda #1
        sta RW
        lda #9
        sta RH
        lda #BLACK
        CALL setcolor
        CALL fillrect
@nf:    inc DI
        lda DI
        cmp #4
        bcs *+5
        jmp @f
        jmp nd_msgs
; WLAN-Modem: Baudrate und Hinweis zum Anschluss
nd_drmdm:
        WS ws_baud
        ldx #WX+10
        ldy #WY+45
        jsr nd_text
        lda #WY+42
        sta NDPY
        lda #WX+112
        sta RX
        lda #WY+42
        sta RY
        lda #44
        sta RW
        lda #13
        sta RH
        jsr nd_sunk
        lda #WX+116
        sta SX
        lda #WY+45
        sta SY
        lda #BLACK
        CALL setcolor
        jsr nd_baud
        CALL drawnum
        lda #WX+158
        jsr nd_pm
        lda #'-'
        CALL putch
        lda #WX+174
        jsr nd_pm
        lda #'+'
        CALL putch
        WS ws_adrmdm
        ldx #WX+10
        ldy #WY+62
        jsr nd_text
; Proxy-Feld, Meldungen und Knoepfe
nd_msgs:
        lda #ND_PF
        jsr nd_rowy
        sta DY
        jsr nd_cogs
        bcc @lp
        WS ws_dns2
        bra @l2
@lp:    WS ws_proxy
@l2:    ldx #WX+10
        ldy DY
        iny
        iny
        iny
        jsr nd_text
        lda #ND_FX
        sta RX
        lda DY
        sta RY
        lda #ND_FW+20
        sta RW
        lda #13
        sta RH
        jsr nd_sunk
        lda #ND_FX+3
        sta SX
        lda DY
        clc
        adc #3
        sta SY
        jsr nd_f5
        lda DFOC
        cmp #ND_PF
        bne @nf
        lda SX                  ; Schreibmarke
        inc a
        sta RX
        lda DY
        clc
        adc #2
        sta RY
        lda #1
        sta RW
        lda #9
        sta RH
        lda #BLACK
        CALL setcolor
        CALL fillrect
@nf:    lda DSM1
        beq @m2
        ldx #WX+10
        ldy #WY+130
        jsr nd_text
        lda DSM1X
        cmp #1
        bne @s1
        ldx #DSIP1
        jsr put_ip
        bra @d1
@s1:    cmp #2
        bne @d1
        lda DSLOT
        clc
        adc #'0'
        CALL putch
@d1:    lda DSM1D
        beq @m2
        asl
        tax
        lda nd_dtab,x
        ldy LANG
        beq @dd
        lda nd_dtab_en,x
@dd:    jsr ui_str
@m2:    lda DSM2
        bne @m2t
        jsr nd_cgline
        bra @btn
@m2t:   ldx #WX+10
        ldy #WY+140
        jsr nd_text
        lda DSM2X
        beq @btn
        ldx #DSIP2
        jsr put_ip
@btn:   ; Testen / OK / Abbrechen
        lda #WX+8
        sta RX
        lda #WY+ND_H-24
        sta RY
        lda #60
        sta RW
        lda #15
        sta RH
        jsr nd_btn
        WS ws_test
        jsr ui_width
        lsr
        eor #$FFFF
        sec
        adc #WX+38
        sta DRT
        WS ws_test
        ldx DRT
        ldy #WY+ND_H-20
        jsr nd_text
        BUTTON WX+WW-136,WY+ND_H-24,60,15
        TEXTC WX+WW-106,WY+ND_H-20,t_ok,BLACK
        BUTTON WX+WW-70,WY+ND_H-24,62,15
        TEXTC WX+WW-39,WY+ND_H-20,t_abbr,BLACK
        rts

; Knopf 15x13 bei X=A, Y=WY+24; danach SX/SY/Farbe fuer das Zeichen
nd_pm:  sta RX
        pha
        lda NDPY
        sta RY
        lda #15
        sta RW
        lda #13
        sta RH
        jsr nd_btn
        pla
        clc
        adc #5
        sta SX
        lda #WY+27
        sta SY
        lda NDPY
        clc
        adc #3
        sta SY
        lda #BLACK
        CALL setcolor
        rts

; Haken im Ankreuzfeld bei RX,RY (11x11)
nd_check:
        lda #BLACK
        CALL setcolor
        lda RX
        clc
        adc #3
        sta DI
        lda RY
        clc
        adc #4
        sta DY
        ldx #0
@l:     phx
        lda nd_ckx,x
        and #$00FF
        clc
        adc DI
        sta RX
        lda nd_cky,x
        and #$00FF
        clc
        adc DY
        sta RY
        lda #1
        sta RW
        lda #2
        sta RH
        CALL fillrect
        plx
        inx
        cpx #6
        bcc @l
        rts
        .pushseg
        .segment "RODATA"
nd_ckx: .byte 0,1,2,3,4,5
nd_cky: .byte 1,2,3,2,1,0
nd_dtab:    .word 0, ws_dhcpok, ws_dhcpno, ws_cwifi, ws_cwire
nd_dtab_en: .word 0, ws_dhcpok_en, ws_dhcpno_en, ws_cwifi_en, ws_cwire_en
nd_labs:    .word ws_ip, ws_mask, ws_gw, ws_dns
nd_labs_en: .word ws_ip_en, ws_mask_en, ws_gw_en, ws_dns_en
nd_cn:      .word ws_c_auto, ws_c_w5, ws_c_cogs, ws_c_fuji, ws_c_mari, ws_c_mdm
nd_cn_en:   .word ws_c_auto_en, ws_c_w5_en, ws_c_cogs_en, ws_c_fuji_en, ws_c_mari_en, ws_c_mdm_en
nd_bd:      .word 2400, 9600, 19200, 38400, 57600
        .popseg

; ---------- Klicks ----------
ndlg_click:
        HIT WX+WW-136,WY+ND_H-24,60,15
        bcc @n0
        jmp nd_ok
@n0:    HIT WX+WW-70,WY+ND_H-24,62,15
        bcc @n1
        jmp nd_cancel
@n1:    HIT WX+8,WY+ND_H-24,60,15
        bcc @n2
        jmp nd_test
@n2:    HIT WX+126,WY+24,15,13      ; Karte -
        bcc @n2b
        lda DCSEL
        bne @c1
        lda #NC_LAST+1
@c1:    dec a
        sta DCSEL
        stz DSM1
        stz DSM2
        jmp @pg
@n2b:   HIT WX+142,WY+24,15,13      ; Karte +
        bcc @n2c
        lda DCSEL
        inc a
        cmp #NC_LAST+1
        bcc @c2
        lda #0
@c2:    sta DCSEL
        stz DSM1
        stz DSM2
        jmp @pg
@n2c:   lda DCSEL               ; Slot/Port nur bei Karten im Steckplatz und beim Modem
        cmp #NC_FUJI
        beq @n4j
        cmp #NC_MARI
        beq @n4j
        jsr nd_cogs
        bcc *+5
@n4j:   jmp @n4
        HIT WX+200,WY+24,15,13
        bcc @n3
        lda DCSEL
        cmp #NC_MODEM
        bne @sm
        lda #1
        sta DMPORT
        jmp @rd
@sm:    lda DSLOT
        cmp #2
        bcs *+5
        jmp @rd
        dec DSLOT
        jmp @rd
@n3:    HIT WX+216,WY+24,15,13
        bcc @n4
        lda DCSEL
        cmp #NC_MODEM
        bne @sp
        lda #2
        sta DMPORT
        jmp @rd
@sp:    lda DSLOT
        cmp #7
        bcc *+5
        jmp @rd
        inc DSLOT
        jmp @rd
@n4:    lda DCSEL
        cmp #NC_MODEM
        bne @n4d
        HIT WX+158,WY+42,15,13      ; Baudrate -
        bcc @n4b
        lda DMBAUD
        bne *+5
        jmp @rd
        dec DMBAUD
        jmp @rd
@n4b:   HIT WX+174,WY+42,15,13      ; Baudrate +
        bcc @n4d                ; sonst Proxy-Feld pruefen
        lda DMBAUD
        cmp #4
        bcc *+5
        jmp @rd
        inc DMBAUD
        jmp @rd
@r0:    rts
@n4d:   jsr nd_lock             ; (CoGS page with DHCP: no field takes the cursor)
        bcs @n4e
        lda #ND_PF              ; Proxy-Feld (alle Karten)
        jsr nd_rowy
        sta RY
        lda #ND_FX
        sta RX
        lda #ND_FW+20
        sta RW
        lda #13
        sta RH
        CALL inrect
        bcc @n4e
        lda #ND_PF
        sta DFOC
        bra @rd
@n4e:   jsr nd_adr              ; DHCP und Adressen nur ohne feste andere Karte
        bcs @r0
        HIT WX+8,WY+40,220,14
        bcc @n5
        jsr nd_dhtog
        bra @rd
@n5:    jsr nd_lock
        bcs @r0
        stz DI
@f:     lda DI
        jsr nd_rowy
        sta RY
        lda #ND_FX
        sta RX
        lda #ND_FW
        sta RW
        lda #13
        sta RH
        CALL inrect
        bcc @nx
        lda DI
        sta DFOC
        bra @rd
@nx:    inc DI
        lda DI
        cmp #4
        bcc @f
        rts
@pg:    jsr nd_page
@rd:    CALL redraw_win
        rts

; ---------- Tasten ----------
ndlg_key:
        lda KEYC
        cmp #$1B
        bne @k1
        jmp nd_cancel
@k1:    cmp #$0D
        bne @k1a
        jmp nd_ok
@k1a:   jsr nd_lock
        bcc @k1b
        rts
@k1b:   lda KEYC
@k2:    cmp #$0A                ; runter: naechstes Feld
        bne @k3
        jsr nd_adr
        bcs @kp
        lda DFOC
        inc a
        cmp #ND_PF+1
        bcc @k2s
        lda #0
@k2s:   sta DFOC
        jmp @rd
@kp:    lda #ND_PF              ; ohne Adressfelder nur der Proxy
        sta DFOC
        jmp @rd
@k3:    cmp #$0B
        bne @k4
        jsr nd_adr
        bcs @kp
        lda DFOC
        dec a
        bpl @k3s
        lda #ND_PF
@k3s:   cmp #ND_PF+1
        bcc @k3t
        lda #ND_PF
@k3t:   sta DFOC
        bra @rd
@k4:    lda DFOC
        cmp #ND_PF
        bne @k4a
        jmp nd_pkey
@k4a:   jsr nd_adr
        bcs @r
        ldx DFOC
        bmi @r
        lda DFOC
        asl
        asl
        asl
        asl
        tax                     ; X = Feldanfang
        lda KEYC
        cmp #$7F                ; Entf
        beq @del
        cmp #$08                ; Pfeil links wie Entf
        beq @del
        cmp #'.'
        beq @add
        cmp #'0'
        bcc @r
        cmp #'9'+1
        bcs @r
@add:   lda DFLD,x
        and #$00FF
        cmp #15
        bcs @r
        inc a
        sep #$20
        sta DFLD,x
        rep #$20
        stx DI
        clc
        adc DI
        tax
        lda KEYC
        sep #$20
        sta DFLD,x
        rep #$20
        bra @rd
@del:   lda DFLD,x
        and #$00FF
        beq @r
        dec a
        sep #$20
        sta DFLD,x
        rep #$20
@rd:    CALL redraw_win
@r:     rts

; Taste im Proxy-Feld: druckbare Zeichen ohne Leerzeichen, Entf
nd_pkey:
        jsr nd_cogs
        bcc *+5
        jmp nd_k2
        lda KEYC
        cmp #$7F
        beq @del
        cmp #$08
        beq @del
        cmp #'!'
        bcc @r
        cmp #$7F
        bcs @r
        lda DPRX
        and #$00FF
        cmp #21
        bcs @r
        inc a
        sep #$20
        sta DPRX
        rep #$20
        tax
        lda KEYC
        sep #$20
        sta DPRX,x
        rep #$20
        bra @rd
@del:   lda DPRX
        and #$00FF
        beq @r
        dec a
        sep #$20
        sta DPRX
        rep #$20
@rd:    CALL redraw_win
@r:     rts

; Felder pruefen und nach NCFG, Slot/DHCP uebernehmen. C=1 bei Fehler
nd_apply:
        jsr dc_clear
        jsr nd_cogs             ; CoGS fork: the card keeps its own addresses
        bcc @std
        jsr nd_cgapply
        bcc @ok
        rts
@std:   jsr nd_adr              ; Adressen nur pruefen, wenn sie benutzt werden
        bcs @ok
        stz DI
@l:     lda DI
        asl
        asl
        asl
        asl
        clc
        adc #DFLD
        tax
        lda DI
        asl
        asl
        clc
        adc #NCFG
        tay
        jsr nd_parse
        bcs @bad
        inc DI
        lda DI
        cmp #4
        bcc @l
@ok:    lda NCARD               ; alte Verbindung beenden (Modem auflegen, Marinetti abmelden)
        beq @nc
        jsr tcp_close
@nc:    ldx #22                 ; Proxy uebernehmen
@px:    lda DPRX,x
        sta PROXP,x
        dex
        dex
        bpl @px
        lda DSLOT
        sta NCSLOT
        lda DDHCP
        sta NDHCP
        lda DCSEL
        sta NCSEL
        lda DMPORT
        sta MDPORT
        lda DMBAUD
        sta MDBAUD
        stz NSTATE              ; beim naechsten Mal neu einrichten
        stz NCARD
        stz NCAPS
        clc
        rts
@bad:   lda DI
        sta DFOC
        WS ws_badip
        sta DSM1
        stz DSM1X
        stz DSM1D
        stz DSM2
        sec
        rts

; Text a.b.c.d (Laengenbyte bei X) -> 4 Bytes ab Y. C=1 wenn ungueltig
nd_parse:
        sty NTOP
        lda a:0,x
        and #$00FF
        stx NI
        clc
        adc NI
        sta NJ                  ; letztes Zeichen
        inc NI
        stz WT3                 ; Teile
@oct:   stz WT
        stz WV                  ; Ziffern
@dig:   lda NI
        cmp NJ
        beq @in
        bcs @st
@in:    ldx NI
        lda a:0,x
        and #$00FF
        cmp #'.'
        beq @st
        sec
        sbc #'0'
        cmp #10
        bcs @bad
        sta WT2
        lda WT
        asl
        asl
        clc
        adc WT
        asl
        clc
        adc WT2
        sta WT
        cmp #256
        bcs @bad
        inc WV
        inc NI
        bra @dig
@st:    lda WV
        beq @bad
        lda WT3
        cmp #4
        bcs @bad
        ldx NTOP
        lda WT
        sep #$20
        sta a:0,x
        rep #$20
        inc NTOP
        inc WT3
        lda NI
        cmp NJ
        beq @dot
        bcs @end
@dot:   inc NI                  ; Punkt ueberspringen
        lda NI
        dec a
        cmp NJ                  ; Punkt am Ende: Fehler
        beq @bad
        bra @oct
@end:   lda WT3
        cmp #4
        bne @bad
        clc
        rts
@bad:   sec
        rts

; Abbrechen: beim naechsten Mal Einstellungen neu lesen
nd_cancel:
        stz NPLD
        stz NSTATE
        CALL close_win
        rts

nd_ok:  jsr nd_apply
        bcc @ok
        CALL redraw_win
        rts
@ok:    jsr net_save
        CALL close_win
        rts

nd_test:
        jsr nd_test1
        jsr nd_cogs             ; CoGS fork: the fields follow what the card has now
        bcc @r
        jsr nd_cgload
        CALL redraw_win
@r:     rts
nd_test1:
        jsr nd_apply
        bcc @go
        CALL redraw_win
        rts
@go:    WS ws_testing
        sta DSM1
        stz DSM1X
        stz DSM1D
        stz DSM2
        CALL redraw_win
        stz NABORT
        jsr net_start
        bcs *+5
        jmp @card
        lda NERR                ; Meldung je nach Karte
        cmp #NE_MEM
        bne @nm
        WS ws_e_mem
        jmp @m0
@nm:    cmp #NE_MARI
        bne @nd
        WS ws_nomari
        bra @m0
@nd:    cmp #NE_MDM
        bne @nl
        WS ws_nomdm
        bra @m0
@nl:    cmp #NE_LINK
        bne @nf
        WS ws_e_link
        bra @m0
@nf:    lda DCSEL
        cmp #NC_FUJI
        bne @na
        WS ws_nofuji
        bra @m0
@na:    cmp #NC_MODEM
        bne @ns
        WS ws_nomdm
        bra @m0
@ns:    lda DCSEL               ; automatisch: keine Karte gefunden
        bne @sl
        WS ws_nocard2
        bra @m0
@sl:    WS ws_nocard            ; Uthernet II / CoGS: "in Slot n"
        sta DSM1
        lda #2
        sta DSM1X
        stz DSM1D
        CALL redraw_win
        rts
@m0:    sta DSM1
        stz DSM1X
        stz DSM1D
        CALL redraw_win
        rts
@card:  jsr nd_msgcard
        lda NCARD               ; FujiNet, Modem: Namen loest die Karte auf
        cmp #NC_FUJI
        beq @dc
        cmp #NC_MODEM
        bne @dp
@dc:    WS ws_dnscard
        sta DSM2
        stz DSM2X
        CALL redraw_win
        rts
@dp:    jsr net_ptr             ; DNS-Probe
        ldx #0
        ldy #WB_HOST
@h:     lda nd_test_host_m,x
        sep #$20
        sta [PSRC],y
        rep #$20
        iny
        inx
        cpx #13
        bcc @h
        jsr net_resolve
        bcs @dbad
        WS ws_dnsok
        sta DSM2
        lda #1
        sta DSM2X
        lda DIP
        sta DSIP2
        lda DIP+2
        sta DSIP2+2
        CALL redraw_win
        rts
@dbad:  WS ws_dnsbad
        sta DSM2
        stz DSM2X
        CALL redraw_win
        rts
        .pushseg
        .segment "RODATA"
nd_test_host_m: .byte 12,"frogfind.com"
        .popseg
