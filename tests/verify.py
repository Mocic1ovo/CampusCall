"""Fail if calls silently degrade to audio, lose ICE, or never finish."""
import re,sys
from pathlib import Path
r=Path(__file__).parent/'results'
for mode in sys.argv[1:] or ['voice','video','reject','ice']:
    for side in 'AB':
        t=(r/f'{mode}-{side}.log').read_text('utf8')
        def require(ok,what):
            if not ok:raise RuntimeError(f'{mode}/{side} {what}')
        require('INVITE sip:' in t and '180 Ringing' in t and 'ACK sip:' in t,'incomplete SIP setup')
        if mode=='reject':
            require('486 Busy Here' in t and 'MEDIA ' not in t,'reject')
            continue
        require('BYE sip:' in t and t.count('200 OK')>=2,'incomplete teardown')
        data=[list(map(int,row)) for row in re.findall(r'MEDIA \S+ tx=(\d+) rx=(\d+).*? tx=(\d+) rx=(\d+)',t)]
        require(len(data)>=6 and min(data[-1][:2])>120,'audio transport')
        if mode=='voice':
            require(sum(data[-1][2:])==0,'unexpected video')
        else:
            require('H264' in t and min(data[-1][2:])>20,'video transmission')
            require(min(map(int,re.findall(r'FRAMES local=(\d+) remote=(\d+)',t)[-1]))>30,'video frames')
            if side=='A':
                require('视频发送已暂停' in t and '视频发送已恢复' in t and data[-1][2]>data[3][2]+5,'video resume')
            if mode=='ice':require(t.count('host → host')>=2,'ICE pair missing')
            if mode=='cloud':
                require('双方已就绪' in t and 'WSS / 本机桥接' in t,'missing Cloudflare signaling')
                require('音频 ICE  ' in t and '视频 ICE  ' in t,'ICE selection')
                require('本地 SDP 候选' in t and '对端 SDP 候选' in t,'SDP exchange')
    print(mode,'PASS')
