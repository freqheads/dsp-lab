import test from 'node:test';
import assert from 'node:assert/strict';
import { _Connection, BrowserPage } from '../src/dsp_lab/browser_runtime/client.mjs';

class Socket extends EventTarget {
  sent=[];
  send(data) { this.sent.push(JSON.parse(data)); }
  reply(data) { this.dispatchEvent(new MessageEvent('message',{data:JSON.stringify(data)})); }
  close() { this.dispatchEvent(new Event('close')); }
}

test('RPC IDs match out-of-order responses',async()=>{
  const socket=new Socket(), connection=new _Connection(socket,100);
  const one=connection.call('one'),two=connection.call('two');
  socket.reply({id:2,result:{value:2}});socket.reply({id:1,result:{value:1}});
  assert.deepEqual(await one,{value:1});assert.deepEqual(await two,{value:2});
  assert.equal(connection.pending.size,0);connection.close();
});

test('Protocol errors, command deadlines and disconnects reject pending calls',async()=>{
  const socket=new Socket(),connection=new _Connection(socket,10);
  let request=connection.call('bad');socket.reply({id:1,error:{message:'unsupported'}});
  await assert.rejects(request,/unsupported/);
  await assert.rejects(connection.call('slow'),/timeout/);
  request=connection.call('disconnect');socket.close();
  await assert.rejects(request,/closed/);assert.equal(connection.pending.size,0);
});

test('False checks fail and preserve their names',async()=>{
  const page=new BrowserPage({call:async()=>{},close(){}},'.');
  await assert.rejects(page.check('preset',async()=>false),/preset/);
  assert.equal(page.checks[0].status,'failed');
  await assert.rejects(page.check('preset',async()=>{}),/Duplicate/);
});

test('Page evaluation propagates browser exceptions',async()=>{
  const page=new BrowserPage({call:async()=>({exceptionDetails:{exception:{description:'broken UI'}}})},'.');
  await assert.rejects(page.evaluate('bad()'),/broken UI/);
});

test('A failed drag still releases the pointer',async()=>{
  const events=[];
  const connection={call:async(method,params)=>{
    if(method==='Runtime.evaluate')return {result:{value:{x:100,y:200}}};
    events.push(params.type);
    if(params.type==='mouseMoved')throw Error('target disappeared');
    return {};
  }};
  const page=new BrowserPage(connection,'.');
  await assert.rejects(page.drag('#knob',{dy:-30}),/disappeared/);
  assert.deepEqual(events,['mousePressed','mouseMoved','mouseReleased']);
});

test('Screenshot traversal and remote DevTools endpoints are rejected',async()=>{
  const page=new BrowserPage({call:async()=>{throw Error('must not call')}},'.');
  await assert.rejects(page.screenshot('../leak.png'),/basename/);
  await assert.rejects(BrowserPage.connect('https://example.com', '.'),/loopback/);
});
