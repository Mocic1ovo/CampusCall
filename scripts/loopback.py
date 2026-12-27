"""Allow ICE host candidates on explicitly bound test loopback only."""
from pathlib import Path
src = Path(__file__).resolve().parents[1]/'.work/deps/pjproject-2.18/pjsip/src/pjsua-lib/pjsua_media.c'
b = src.read_bytes()
anchor = b'ice_cfg.stun_tp[i].cfg.port_range = (pj_uint16_t)cfg->port_range;'
addition = b'if (pj_strcmp2(&cfg->bound_addr, "127.0.0.1")==0) ice_cfg.stun_tp[i].loop_addr = PJ_TRUE;'
if addition not in b:
    assert b.count(anchor) == 1
    src.write_bytes(b.replace(anchor, addition + bytes([10])+b'            '+anchor))
sock=src.parents[3]/'pjlib/src/pj/sock_bsd.c'
b=sock.read_bytes()
insert=b'''
    if (*len>0 && to && ((const struct sockaddr*)to)->sa_family==AF_INET &&
        ntohl(((const struct sockaddr_in*)to)->sin_addr.s_addr)==0x7f000001) {
        struct sockaddr_in me;
        int sz=sizeof(me);
        extern void campus_datagram(unsigned,unsigned,const void*,int);
        if(getsockname(OS_SOCK(sock),(struct sockaddr*)&me,&sz)==0 && ntohl(me.sin_addr.s_addr)==0x7f000001)
            campus_datagram(ntohs(me.sin_port),ntohs(((const struct sockaddr_in*)to)->sin_port),buf,(int)*len);
    }
'''
if b'campus_datagram' not in b:
    i=b.index(b';',b.index(b'*len = sendto(OS_SOCK(sock)'))+1
    sock.write_bytes(b[:i]+insert+b[i:])
