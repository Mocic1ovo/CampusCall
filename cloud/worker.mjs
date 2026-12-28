// Relay two peers' SIP datagrams. Never store SDP or media.
const refuse = status => new Response(null, { status });
async function digest(value) {
  const bytes = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(value));
  return Array.from(new Uint8Array(bytes), x => x.toString(16).padStart(2,'0')).join('');
}
export default {
  async fetch(request, env) {
    const u = new URL(request.url);
    if (u.pathname === '/health') return Response.json({service:'CampusCall',version:1});
    if (u.pathname !== '/v1/call' || request.method !== 'GET' || u.search) return refuse(404);
    if (request.headers.get('Upgrade')?.toLowerCase() !== 'websocket') return refuse(426);
    const room=request.headers.get('X-CC-Room') || '', side=request.headers.get('X-CC-Side');
    if (!/^[0-9a-f]{32}$/.test(room) || !['A','B'].includes(side)) return refuse(400);
    if (side==='A') {
      const key=request.headers.get('X-CC-Owner') || '';
      if (!key || await digest(key) !== env.OWNER_HASH) return refuse(403);
    }
    const h=new Headers(request.headers);
    h.delete('X-CC-Owner');
    return env.ROOMS.get(env.ROOMS.idFromName('pair')).fetch(new Request(request,{headers:h}));
  }
};
async function ice(env) {
  if (!env.TURN_KEY_ID || !env.TURN_KEY_API_TOKEN) return {};
  const url='https://rtc.live.cloudflare.com/v1/turn/keys/'+env.TURN_KEY_ID+'/credentials/generate-ice-servers';
  try {
    const r=await fetch(url,{method:'POST',headers:{Authorization:'Bearer '+env.TURN_KEY_API_TOKEN,
      'Content-Type':'application/json'},body:JSON.stringify({ttl:7200}),signal:AbortSignal.timeout(6000)});
    if (r.ok) {
      const entries=(await r.json()).iceServers;
      const cred=[entries].flat().find(e=>e?.username && e?.credential);
      if (cred) return {username:cred.username,password:cred.credential};
    }
  } catch { /* retain the STUN-only path */ }
  return {turnError:true};
}
export class Room {
  constructor(ctx,env) { this.ctx=ctx; this.env=env; }
  socket(side) { return this.ctx.getWebSockets(side).find(s=>s.readyState===1); }
  async fetch(req) {
    const room=req.headers.get('X-CC-Room'),side=req.headers.get('X-CC-Side');
    const a=this.socket('A');
    if (side==='B' && a?.deserializeAttachment()?.room !== room) return refuse(404);
    if (this.socket(side)) return refuse(409);
    const [client,ws]=Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(ws,[side]);
    ws.serializeAttachment({room,side,ready:false,since:Date.now(),n:0});
    this.ctx.waitUntil(ice(this.env).then(config=>{
      if(ws.readyState===1) ws.send(JSON.stringify({type:'setup',...config}));
    }));
    return new Response(null,{status:101,webSocket:client});
  }
  webSocketMessage(ws,msg) {
    const me=ws.deserializeAttachment(),peer=this.socket(me.side==='A'?'B':'A');
    const other=peer?.deserializeAttachment();
    if (Date.now()-me.since>1000) {me.n=0; me.since=Date.now();}
    if (++me.n>48) return ws.close(1008,'rate');
    if (msg==='ready' && !me.ready) {
      me.ready=true; ws.serializeAttachment(me);
      if(other?.ready && other.room===me.room){
        for (const s of [ws,peer]) s.send('{"type":"paired"}');
      } else ws.send('{"type":"waiting"}');
      return;
    }
    ws.serializeAttachment(me);
    if(msg==='leave') {ws.send('{"type":"bye"}');ws.close(1000,'left');return;}
    if(msg==='ping') return ws.send('{"type":"pong"}');
    if(!(msg instanceof ArrayBuffer) || msg.byteLength>16384 || msg.byteLength<12) return ws.close(1008,'packet');
    const first=new TextDecoder().decode(new Uint8Array(msg,0,Math.min(msg.byteLength,80)));
    if (!/^(INVITE |ACK |BYE |CANCEL |UPDATE |PRACK |OPTIONS |INFO |SIP\/2\.0 )/.test(first)) return ws.close(1008,'sip');
    if(me.ready && other?.ready && other.room===me.room) peer.send(msg);
  }
  webSocketClose(ws) {
    if(ws.readyState===2) ws.close(1000,'closed');
    const me=ws.deserializeAttachment();
    const peer=this.socket(me.side==='A'?'B':'A');
    if(peer?.deserializeAttachment()?.room===me.room && !this.socket(me.side)) {
      if(me.side==='A') peer.close(1000,'host left');
      else peer.send('{"type":"left"}');
    }
  }
  webSocketError(ws) {this.webSocketClose(ws);}
}
