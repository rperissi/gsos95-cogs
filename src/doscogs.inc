; ================================================================
; GS/OS95, CoGS fork: the CoGS card's network tools in the MS-DOS prompt
; (dos.inc, XCODE4). The same tools as the card's Network Tools page and
; the CoGS CDA, with the Windows 95 command names:
;   PING [-t] [-n count] host     ICMP echo; TCP port 80 if no echo comes back
;   TRACERT [-h hops] host        one hop per TRACEROUTE call
;   NSLOOKUP host                 every address the card's resolver returns
;   IPCONFIG [/ALL]               NETINFO, STATUS and the firmware version
;   PORTCHK host [port]           timed TCP connect (TCPING is the same)
;   MYIP                          LAN address and the public one (any card)
;   NETTEST                       DNS, TCP and TLS in one go (any card)
; PING, NSLOOKUP and IPCONFIG hand over to Marc's routines in dosnet.inc
; when the card is not a CoGS. The card does the work: one command frame
; out, one reply frame back (cg_tool in cogs.inc), reply bytes in DSBUF_.
; Esc or Ctrl-C stops a running command.
; ================================================================
        .pushseg
        .segment "BSS"
CTOPT:  .res 2                  ; bit 0 -t, bit 1 /ALL
CTNUM:  .res 2
CTCNT:  .res 2                  ; -n count (0 = not given)
CTHOPS: .res 2                  ; -h hops (0 = not given)
CTSENT: .res 2
CTRECV: .res 2
CTMIN:  .res 2
CTMAX:  .res 2
CTSUM:  .res 4
CTRTT:  .res 2
CTIP:   .res 4                  ; address of the target
CTDEAD: .res 2                  ; the card has no ICMP: TCP only
CTTCP:  .res 2                  ; this reply came from the TCP probe
CTNOTCP: .res 2                 ; a TCP probe got no reply at all: no more of them
CTTTL:  .res 2
CTPORT: .res 2
CTV:    .res 2
CTW:    .res 2
CTN:    .res 2
CTB:    .res 8
        .popseg

; ---------- command line ----------
; skip the rest of a word, then the spaces after it. X = index into the line
c_skw:  cpx DSLN_
        bcs c_sks
        lda DSUP_,x
        and #$00FF
        cmp #' '
        beq c_sks
        inx
        bra c_skw
c_sks:  cpx DSLN_
        bcs @r
        lda DSUP_,x
        and #$00FF
        cmp #' '
        bne @r
        inx
        bra c_sks
@r:     rts

; decimal number at X -> CTNUM, X behind it
c_getn: stz CTNUM
@l:     cpx DSLN_
        bcs @r
        lda DSUP_,x
        and #$00FF
        sec
        sbc #'0'
        cmp #10
        bcs @r
        pha
        lda CTNUM
        asl
        asl
        clc
        adc CTNUM
        asl
        sta CTNUM
        pla
        clc
        adc CTNUM
        sta CTNUM
        inx
        bra @l
@r:     rts

; options: -t, -n count, -h hops, /all ('-' or '/'), in front of the host
; or behind it ("ping -t host", "ping host -t"). DSA_ ends up on the first
; word that is not an option
c_opts: stz CTOPT
        stz CTCNT
        stz CTHOPS
        ldx DSA_
@l:     jsr c_opt1
        bcs @h
        stx DSA_
        bra @l
@h:     jsr c_skw               ; past the host
@l2:    jsr c_opt1
        bcc @l2
        rts

; X at an option: it is taken, X is behind it and its spaces, C=0. C=1: no
; option there
c_opt1: cpx DSLN_
        bcs @no
        lda DSUP_,x
        and #$00FF
        cmp #'-'
        beq @o
        cmp #'/'
        beq @o
@no:    sec
        rts
@o:     inx
        lda DSUP_,x
        and #$00FF
        inx
        cmp #'T'
        bne @n
        lda #1
        tsb CTOPT
        bra @sk
@n:     cmp #'A'
        bne @c
        lda #2
        tsb CTOPT
        bra @sk
@c:     cmp #'N'
        bne @h
        jsr c_sks
        jsr c_getn
        lda CTNUM
        sta CTCNT
        bra @sk
@h:     cmp #'H'
        bne @sk
        jsr c_sks
        jsr c_getn
        lda CTNUM
        sta CTHOPS
@sk:    jsr c_skw
        clc
        rts

; a host is needed. C=1: message printed
c_need: lda DSA_
        cmp DSLN_
        bcc @r
        lda #DS_NEEDP
        jsr d_msg
        sec
@r:     rts

; ---------- output ----------
; A in decimal, no separators, right-aligned in X columns (0 = as wide as needed)
c_dec:  sta CTV
        stx CTW
        ldx #0
@dv:    lda #0
        ldy #16
@b:     asl CTV
        rol a
        cmp #10
        bcc @n
        sbc #10
        inc CTV
@n:     dey
        bne @b
        ora #'0'
        sta CTB,x
        inx
        lda CTV
        bne @dv
        stx CTN
        lda CTW
        sec
        sbc CTN
        jsr d_spc
        ldx CTN
@o:     dex
        lda CTB,x
        and #$00FF
        phx
        jsr x4_put
        plx
        txa
        bne @o
        rts

; ", "
c_comma:
        lda #','
        jsr x4_put
        lda #' '
        jmp x4_put

; text (length + characters) at A in this bank -> buffer bank from Y on.
; Y ends up behind the copy
c_tobuf:
        jsr x4_kb
        lda NWB
        sta PSRC+2
        stz PSRC
        lda [LP2]
        and #$00FF
        sta DNN
@l:     lda DNN
        beq @r
        inc LP2
        lda [LP2]
        sep #$20
        sta [PSRC],y
        rep #$20
        iny
        dec DNN
        bra @l
@r:     rts

; host name (length + characters) at A in this bank -> WB_HOST
c_sethost:
        ldy #WB_HOST+1
        jsr c_tobuf
        tya
        sec
        sbc #WB_HOST+1
        ldy #WB_HOST
        sep #$20
        sta [PSRC],y
        rep #$20
        rts

; is WB_HOST a dotted number? C=1 yes
c_isip: lda NWB
        sta PSRC+2
        stz PSRC
        ldy #WB_HOST
        lda [PSRC],y
        and #$00FF
        tax
        beq @n
@l:     iny
        lda [PSRC],y
        and #$00FF
        cmp #'.'
        beq @k
        cmp #'0'
        bcc @n
        cmp #'9'+1
        bcs @n
@k:     dex
        bne @l
        sec
        rts
@n:     clc
        rts

; "name [a.b.c.d]", or just the number when that is what was typed
c_target:
        jsr d_phost
        jsr c_isip
        bcs @r
        lda #' '
        jsr x4_put
        lda #'['
        jsr x4_put
        ldx #CTIP
        jsr d_ip
        lda #']'
        jsr x4_put
@r:     rts

; ---------- card and errors ----------
; network up. C=1: message printed
c_netup:
        stz NABORT
        JSLF xf_net_start
        bcc @r
        jmp c_nerr
@r:     rts

; message for NERR, with the ones d_neterr has no text for. C=1
c_nerr: lda NERR
        ldx #DS_NLINK
        cmp #8                  ; NE_LINK
        beq @m
        ldx #DS_NTLS
        cmp #9                  ; NE_TLS
        beq @m
        ldx #DS_NCERT
        cmp #10                 ; NE_CERT
        beq @m
        jmp d_neterr
@m:     txa
        jsr d_msg
        sec
        rts

; the card has to be a CoGS. C=1: message printed. Clears what an earlier,
; stopped command may have left on its way
c_cogs: lda NCARD
        cmp #2                  ; NC_COGS
        beq @y
        lda #DS_NEEDCG
        jsr d_msg
        sec
        rts
@y:     JSLF xf_cg_flush
        clc
        rts

; command A with X bytes from CXPRE and the name in WB_HOST (c_cmd), or
; with nothing after it (c_cmd0). Reply in DSBUF_. C=1: see cg_tool.
; The card answers RESOLVE, ICMP_PING and TRACEROUTE within 3 to 5 s, so
; they get 15. TCP_PING has no deadline on the card (a filtered port only
; answers when the TCP stack gives up, a minute or more), so c_tcp waits
; 10 s like the card's own port check and then calls it "no answer"
c_cmd:  ldy #900
c_cmdy: sta CXOP
        stx CXPN
        sty CXTMO
        stz CXRAW               ; the panel's extras (cogspanel.inc) stay off
        stz CXDST
        lda #1
        sta CXHOST
        JSLF xf_cg_tool
        rts
c_cmd0: sta CXOP
        stz CXPN
        stz CXHOST
        stz CXRAW
        stz CXDST
        lda #900
        sta CXTMO
        JSLF xf_cg_tool
        rts

; TCP_PING to the port in CXPRE. C=0: reply in DSBUF_ (result, time,
; address). C=1 and A=3: nothing came in 10 s. C=1 and A=$FF: NERR, CXERR.
; A probe given up on is still open on the card; its late reply is thrown
; away by the flush at the start of the next command
c_tcp:  lda #$0C
        ldx #2
        ldy #600
        jsr c_cmdy
        bcc @r
        lda CXERR
        bne @f
        lda NERR
        cmp #5                  ; NE_TIME
        bne @f
        lda #3
        sec
        rts
@f:     lda #$FF
        sec
@r:     rts

; message for the card's result code A. C=0 for the two a probe can go on
; after (3 no answer, 4 refused), C=1 for the rest
c_cerr: cmp #3
        bne @1
        lda #DS_NTIME
        jsr d_msg
        clc
        rts
@1:     cmp #4
        bne @2
        lda #DS_NCONN
        jsr d_msg
        clc
        rts
@2:     ldx #DS_NLINK
        cmp #1
        beq @m
        ldx #DS_NDNS
        cmp #2
        beq @m
        ldx #DS_OLDFW
        cmp #11
        beq @m
        pha
        lda #DS_NOTH
        jsr d_msg
        pla
        ldx #0
        jsr c_dec
        jsr x4_nl
        sec
        rts
@m:     txa
        jsr d_msg
        sec
        rts

; message after cg_tool came back with C=1
c_terr: lda CXERR
        bne @c
        jmp c_nerr
@c:     jsr c_cerr
        sec
        rts

; WB_HOST -> CTIP, all addresses in DSBUF_+2, count in DSBUF_+1.
; C=1: message printed
c_lookup:
        lda #$0B                ; RESOLVE
        ldx #0
        jsr c_cmd
        bcc @a
        jmp c_terr
@a:     lda DSBUF_
        and #$00FF
        bne @bad
        lda DSBUF_+1
        and #$00FF
        bne @ok
        lda #2
@bad:   jsr c_cerr
        sec
        rts
@ok:    lda DSBUF_+2
        sta CTIP
        lda DSBUF_+4
        sta CTIP+2
        clc
        rts

; ---------- time ----------
c_tick: pha
        pha
        TOOL $2503              ; GetTick
        pla
        sta DNT0
        pla
        sta DNT0+2
        rts

; wait until a second has gone by since c_tick. C=1: Esc or Ctrl-C
c_pace: JSLF xf_net_esc
        bcs @r
        pha
        pha
        TOOL $2503
        pla
        sec
        sbc DNT0
        tax
        pla
        txa
        cmp #60
        bcc c_pace
        clc
@r:     rts

; ---------- PING [-t] [-n count] host ----------
c_ping: jsr c_opts
        jsr c_need
        bcc *+3
        rts
        jsr c_netup
        bcc *+3
        rts
        lda NCARD
        cmp #2
        beq @cg
        jmp d_ping              ; other cards: Marc's timed connect
@cg:    JSLF xf_cg_flush
        lda DSA_
        ldx DSLN_
        jsr d_host
        jsr c_lookup
        bcc *+3
        rts
        lda #DS_PING1
        jsr d_msg
        jsr c_target
        lda #':'
        jsr x4_put
        jsr x4_nl
        jsr x4_nl
        lda CTCNT
        bne @c1
        lda #4
        sta CTCNT
@c1:    stz CTSENT
        stz CTRECV
        stz CTMAX
        stz CTSUM
        stz CTSUM+2
        stz CTDEAD
        stz CTNOTCP
        lda #$FFFF
        sta CTMIN
@loop:  jsr c_tick
        jsr c_echo
        bcc @rep
        cmp #$FF
        beq @tr
        inc CTSENT              ; the card answered: no echo, refused, ...
        jsr c_cerr
        bcc @next
        jmp c_pstat
@tr:    lda CXERR               ; no frame from the card, or Esc
        bne @te
        lda NERR
        cmp #6                  ; NE_ABRT
        beq @st
@te:    jsr c_terr
@st:    jmp c_pstat
@rep:   inc CTSENT
        inc CTRECV
        lda CTRTT
        cmp CTMIN
        bcs @m1
        sta CTMIN
@m1:    cmp CTMAX
        bcc @m2
        sta CTMAX
@m2:    clc
        adc CTSUM
        sta CTSUM
        bcc @m3
        inc CTSUM+2
@m3:    lda #DS_PREP
        jsr d_msg
        ldx #CTIP
        jsr d_ip
        lda #DS_PTIM
        jsr d_msg
        lda CTRTT
        ldx #0
        jsr c_dec
        lda #DS_PMS
        ldx CTTCP
        beq @m4
        lda #DS_PMSTCP
@m4:    jsr d_msg
@next:  lda CTOPT
        and #1
        bne @pace
        dec CTCNT
        beq @st
@pace:  jsr c_pace
        bcs @st
        jmp @loop

; one echo. C=0: time in CTRTT, address in CTIP. C=1: A = the card's result
; code, or $FF when no reply frame came (NERR, CXERR)
c_echo: stz CTTCP
        lda CTDEAD
        bne @tcp
        lda #$0D                ; ICMP_PING
        ldx #0
        jsr c_cmd
        bcc @rep
        lda CXERR
        cmp #11                 ; UNSUPPORTED: this card has no ICMP
        bne @fail
        inc CTDEAD
        bra @tcp
@rep:   lda DSBUF_
        and #$00FF
        beq @ok
        cmp #3                  ; no echo came back: many hosts drop ICMP
        bne @bad
@tcp:   lda CTNOTCP             ; one unanswered TCP probe is enough: each
        beq @t1                 ; one holds a connection open on the card
        lda #3
        bra @bad
@t1:    inc CTTCP
        lda #80
        sta CXPRE
        jsr c_tcp
        bcc @t2
        cmp #$FF
        beq @fail
        inc CTNOTCP
        bra @bad
@t2:    lda DSBUF_
        and #$00FF
        beq @ok
@bad:   sec
        rts
@ok:    lda DSBUF_+1
        sta CTRTT
        lda DSBUF_+3
        sta CTIP
        lda DSBUF_+5
        sta CTIP+2
        clc
        rts
@fail:  lda #$FF
        sec
        rts

; statistics, also after Esc
c_pstat:
        lda CTSENT
        bne @go
        rts
@go:    lda #DS_PST1
        jsr d_msg
        ldx #CTIP
        jsr d_ip
        lda #DS_PST2
        jsr d_msg
        lda CTSENT
        ldx #0
        jsr c_dec
        lda #DS_PST3
        jsr d_msg
        lda CTRECV
        ldx #0
        jsr c_dec
        lda #DS_PST4
        jsr d_msg
        lda CTSENT
        sec
        sbc CTRECV
        pha
        ldx #0
        jsr c_dec
        lda #' '
        jsr x4_put
        lda #'('
        jsr x4_put
        pla
        ldx CTSENT              ; both under 600, so lost * 100 fits 16 bits
@sc:    cpx #600
        bcc @pc
        lsr
        pha
        txa
        lsr
        tax
        pla
        bra @sc
@pc:    phx
        ldx #100
        jsr d4_mul
        plx
        jsr d4_div
        ldx #0
        jsr c_dec
        lda #DS_PST5
        jsr d_msg
        lda CTRECV
        beq @r
        lda #DS_PST6
        jsr d_msg
        lda CTMIN
        ldx #0
        jsr c_dec
        lda #DS_PST7
        jsr d_msg
        lda CTMAX
        ldx #0
        jsr c_dec
        lda #DS_PST8
        jsr d_msg
        lda CTSUM               ; average = CTSUM / CTRECV
        sta DSN_
        lda CTSUM+2
        sta DSN_+2
        lda #0
        ldy #32
@l:     asl DSN_
        rol DSN_+2
        rol a
        bcs @s
        cmp CTRECV
        bcc @n
@s:     sbc CTRECV
        inc DSN_
@n:     dey
        bne @l
        lda DSN_
        ldx #0
        jsr c_dec
        lda #DS_PMS
        jmp d_msg
@r:     rts

; ---------- TRACERT [-h hops] host ----------
c_tracert:
        jsr c_opts
        jsr c_need
        bcc *+3
        rts
        jsr c_netup
        bcc *+3
        rts
        jsr c_cogs
        bcc *+3
        rts
        lda DSA_
        ldx DSLN_
        jsr d_host
        jsr c_lookup
        bcc *+3
        rts
        lda CTHOPS
        beq @d
        cmp #65
        bcc @h
@d:     lda #30
        sta CTHOPS
@h:     lda #DS_TRC1
        jsr d_msg
        jsr c_target
        lda #DS_TRC2
        jsr d_msg
        lda CTHOPS
        ldx #0
        jsr c_dec
        lda #DS_TRC3
        jsr d_msg
        lda #1
        sta CTTTL
@loop:  JSLF xf_net_esc
        bcs @abort
        lda CTTTL
        sta CXPRE
        lda #$0E                ; TRACEROUTE: one hop
        ldx #1
        jsr c_cmd
        bcc @rep
        lda CXERR
        bne @te
        lda NERR
        cmp #6
        beq @abort
@te:    jmp c_terr
@abort: lda #DS_NABRT
        jmp d_msg
@rep:   lda DSBUF_
        and #$00FF
        beq @ok
        jmp c_cerr
@ok:    lda CTTTL
        ldx #3
        jsr c_dec
        lda DSBUF_+8
        and #2                  ; nobody answered at this hop
        beq @hop
        lda #DS_TRC4
        jsr d_msg
        bra @nx
@hop:   lda DSBUF_+6
        ldx #6
        jsr c_dec
        lda #DS_TRCMS
        jsr d_msg
        ldx #DSBUF_+2
        jsr d_ip
        jsr x4_nl
@nx:    lda DSBUF_+8
        and #1                  ; that was the target
        bne @done
        lda CTTTL
        cmp CTHOPS
        bcs @done
        inc CTTTL
        jmp @loop
@done:  lda #DS_TRC5
        jmp d_msg

; ---------- NSLOOKUP host ----------
c_nslook:
        jsr c_need
        bcc *+3
        rts
        jsr c_netup
        bcc *+3
        rts
        lda NCARD
        cmp #2
        beq @cg
        jmp d_nslook
@cg:    JSLF xf_cg_flush
        lda DSA_
        ldx DSLN_
        jsr d_host
        lda #DS_NSLS            ; the resolver the card asks
        jsr d_msg
        ldx #NCUR+12
        jsr d_ip
        jsr x4_nl
        jsr x4_nl
        jsr c_lookup
        bcc *+3
        rts
        lda DSBUF_+1
        and #$00FF
        sta CTCNT
        lda #DS_NSL1
        jsr d_msg
        jsr d_phost
        jsr x4_nl
        stz CTTTL
@l:     lda #DS_NSL2
        jsr d_msg
        lda CTTTL
        asl
        asl
        clc
        adc #DSBUF_+2
        tax
        jsr d_ip
        jsr x4_nl
        inc CTTTL
        lda CTTTL
        cmp CTCNT
        bcc @l
        rts

; ---------- PORTCHK host [port] ----------
c_port: jsr c_need
        bcc *+3
        rts
        jsr c_netup
        bcc *+3
        rts
        jsr c_cogs
        bcc *+3
        rts
        lda DSA_
        ldx DSLN_
        jsr d_host
        ldx DSA_
        jsr c_skw
        jsr c_getn
        lda CTNUM
        bne @p
        lda #80
@p:     sta CTPORT
        sta CXPRE
        jsr c_tcp
        bcc @rep
        cmp #3
        beq @fil
        jmp c_terr
@rep:   lda DSBUF_
        and #$00FF
        beq @open
        cmp #3
        beq @fil
        cmp #4
        beq @clo
        jmp c_cerr
@open:  jsr @pp
        lda #DS_PC1
        jsr d_msg
        ldx #DSBUF_+3
        jsr d_ip
        lda #DS_PC2
        jsr d_msg
        lda DSBUF_+1
        ldx #0
        jsr c_dec
        lda #DS_PC3
        jmp d_msg
@clo:   jsr @pp
        lda #DS_PC4
        jmp d_msg
@fil:   jsr @pp
        lda #DS_PC5
        jmp d_msg
@pp:    lda #DS_PORT
        jsr d_msg
        lda CTPORT
        ldx #0
        jmp c_dec

; ---------- MYIP: the address here and the one the Internet sees ----------
c_myip: jsr c_netup
        bcc *+3
        rts
        lda #DS_MIP1
        jsr d_msg
        lda NCUR
        ora NCUR+2
        bne @lan
        lda #DS_IPCK
        jsr d_msg
        bra @pub
@lan:   ldx #NCUR
        jsr d_ip
@pub:   jsr x4_nl
        lda #DS_MIP2
        jsr d_msg
        lda #c_ipsrv
        jsr c_sethost
        jsr d_resol
        bcc *+3
        rts
        lda #80
        sta DPORT
        stz NTLS
        JSLF xf_tcp_open
        bcc @o
        jmp c_nerr
@o:     lda #c_ipreq
        ldy #WB_REQ
        jsr c_tobuf
        tya
        sec
        sbc #WB_REQ
        sta WCNT
        lda #WB_REQ
        sta WPTR
        JSLF xf_tcp_write
        bcc @w
        JSLF xf_tcp_close
        jmp c_nerr
@w:     stz WPTR
        lda #$1000
        sta NLIM
        stz NSTRM
        inc NQUIET              ; no browser progress line
        JSLF xf_tcp_readall
        php
        stz NQUIET
        JSLF xf_tcp_close
        plp
        bcc @rd
        jmp c_nerr
@rd:    lda NWB
        sta PSRC+2
        stz PSRC
        ldy #0
@f:     tya                     ; the answer is the first line after the header
        clc
        adc #4
        cmp WPTR
        bcs @none
        lda [PSRC],y
        cmp #$0A0D
        bne @fn
        iny
        iny
        lda [PSRC],y
        dey
        dey
        cmp #$0A0D
        beq @body
@fn:    iny
        bra @f
@body:  iny
        iny
        iny
        iny
        stz DNN
@p:     cpy WPTR
        bcs @pe
        lda [PSRC],y
        and #$00FF
        cmp #'.'
        beq @ch
        cmp #':'
        beq @ch
        cmp #'0'
        bcc @pe
        cmp #'9'+1
        bcc @ch
        ora #$0020
        cmp #'a'
        bcc @pe
        cmp #'f'+1
        bcs @pe
@ch:    phy
        jsr x4_put
        ply
        iny
        inc DNN
        lda DNN
        cmp #46
        bcc @p
@pe:    lda DNN
        beq @none
        jmp x4_nl
@none:  lda #DS_MIPF
        jmp d_msg

c_ipsrv:  .byte 13,"icanhazip.com"
c_ipreq:  .byte c_ipreqe-c_ipreq-1
          .byte "GET / HTTP/1.0",13,10,"Host: icanhazip.com",13,10
          .byte "User-Agent: GSOS95",13,10,13,10
c_ipreqe:
c_tsthost: .byte 11,"example.com"

; ---------- NETTEST: name lookup, a TCP connect, a TLS handshake ----------
c_nettest:
        jsr c_netup
        bcc *+3
        rts
        lda #DS_NT0
        jsr d_msg
        lda #c_tsthost
        jsr c_sethost
        lda #DS_NT1
        jsr d_msg
        JSLF xf_net_resolve
        bcc @d1
        jmp c_nerr              ; no name, no point in the rest
@d1:    lda #DS_NTOK
        jsr d_msg
        lda DIP
        ora DIP+2
        beq @d2
        jsr c_comma
        ldx #DIP
        jsr d_ip
@d2:    jsr x4_nl
        lda #DS_NT2
        jsr d_msg
        jsr c_tick
        lda #80
        sta DPORT
        stz NTLS
        JSLF xf_tcp_open
        php
        jsr d_ms
        JSLF xf_tcp_close
        plp
        bcc @t1
        jsr c_nerr
        bra @t3
@t1:    lda DSN_
        pha
        lda #DS_NTOK
        jsr d_msg
        jsr c_comma
        pla
        ldx #0
        jsr c_dec
        lda #DS_MS
        jsr d_msg
@t3:    lda #DS_NT3
        jsr d_msg
        lda NCAPS
        and #2                  ; CAP_TLS
        bne @tls
        lda #DS_NTNA
        jmp d_msg
@tls:   stz NABORT
        lda #443
        sta DPORT
        lda #1
        sta NTLS
        JSLF xf_tcp_open
        php
        JSLF xf_tcp_close
        stz NTLS
        plp
        bcc @t2
        jmp c_nerr
@t2:    lda #DS_NTOK
        jsr d_msg
        lda #DS_NTCRT
        jmp d_msg

; ---------- IPCONFIG [/ALL] ----------
c_ipcfg:
        jsr c_opts
        jsr c_netup
        bcc *+3
        rts
        lda NCARD
        cmp #2
        beq @cg
        jmp d_ipcfg
@cg:    JSLF xf_cg_flush
        lda #$00                ; PING: firmware version
        jsr c_cmd0
        bcc *+5
        jmp c_terr
        lda DSBUF_
        sta CTSUM
        lda #$01                ; STATUS: free memory, open connections
        jsr c_cmd0
        bcc *+5
        jmp c_terr
        lda DSBUF_+6
        sta CTMIN
        lda DSBUF_+8
        and #$00FF
        sta CTMAX
        lda #$08                ; NETINFO: stays in DSBUF_ for the rest
        jsr c_cmd0
        bcc *+5
        jmp c_terr
        lda DSBUF_+28           ; SSID length, 0 = cable
        and #$00FF
        cmp #33
        bcc *+5
        lda #32
        sta CTCNT
        lda #DS_IPC0
        jsr d_msg
        lda #DS_IPC1
        jsr d_msg
        lda #DS_IPCS
        jsr d_msg
        lda NCSLOT
        and #$0007
        ldx #0
        jsr c_dec
        lda #DS_IPCF
        jsr d_msg
        lda CTSUM
        and #$00FF
        ldx #0
        jsr c_dec
        lda #'.'
        jsr x4_put
        lda CTSUM+1
        and #$00FF
        cmp #100
        bcs @v3
        jsr d_2d
        bra @v
@v3:    ldx #0
        jsr c_dec
@v:     jsr x4_nl
        lda #DS_IPC8
        jsr d_msg
        lda CTCNT
        bne @wifi
        lda #DS_IPCE
        jsr d_msg
        bra @ad
@wifi:  lda #DS_IPCW
        jsr d_msg
        ldx #0
@s:     lda DSBUF_+29,x
        and #$00FF
        phx
        jsr x4_put
        plx
        inx
        cpx CTCNT
        bcc @s
        lda #'"'
        jsr x4_put
        jsr c_comma
        lda DSBUF_+27           ; signal, a signed byte
        and #$00FF
        cmp #$0080
        bcc @pos
        eor #$00FF
        inc a
        pha
        lda #'-'
        jsr x4_put
        pla
@pos:   ldx #0
        jsr c_dec
        lda #DS_DBM
        jsr d_msg
@ad:    lda #DS_IPC2
        ldx #DSBUF_+1
        jsr @line
        lda #DS_IPC3
        ldx #DSBUF_+5
        jsr @line
        lda #DS_IPC4
        ldx #DSBUF_+9
        jsr @line
        lda CTOPT
        and #2
        bne @all
        rts
@all:   lda #DS_IPC9
        ldx #DSBUF_+13
        jsr @line
        lda DSBUF_+17
        ora DSBUF_+19
        beq @mac
        lda #25
        jsr d_spc
        ldx #DSBUF_+17
        jsr d_ip
        jsr x4_nl
@mac:   lda #DS_IPC7
        jsr d_msg
        stz CTTTL
@m:     ldx CTTTL
        lda DSBUF_+21,x
        and #$00FF
        jsr d_hex2
        inc CTTTL
        lda CTTTL
        cmp #6
        bcs @me
        lda #'-'
        jsr x4_put
        bra @m
@me:    jsr x4_nl
        ldx CTCNT               ; behind the SSID: Marinetti link, GS address
        lda DSBUF_+29,x
        and #$00FF
        beq @mem
        lda #DS_IPCM
        jsr d_msg
        lda CTCNT
        clc
        adc #DSBUF_+31
        tax
        jsr d_ip
        jsr x4_nl
@mem:   lda #DS_IPCH
        jsr d_msg
        lda CTMIN
        ldx #0
        jsr c_dec
        lda #DS_KB
        jsr d_msg
        lda #DS_IPCO
        jsr d_msg
        lda CTMAX
        ldx #0
        jsr c_dec
        jmp x4_nl
@line:  phx
        jsr d_msg
        plx
        jsr d_ip
        jmp x4_nl
