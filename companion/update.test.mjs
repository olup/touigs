import assert from 'node:assert/strict'
import {readUpdate,transfer,versionName} from './public/update.mjs'

assert.equal(versionName(0x10203),'v1.2.3')
const data = new Uint8Array(790123)
for (let i=0;i<data.length;i++) data[i] = (i*7)%251
function device(loss = false, stop = false, bad = false) {
  let phase=0, offset=0
  const received = new Uint8Array(data.length)
  return {
    properties:{writeWithoutResponse:true},
    get result() { return received },
    get state() { return phase },
    async readValue() {
      const v = new DataView(new ArrayBuffer(16))
      v.setUint8(0,1)
      v.setUint8(1,phase)
      v.setUint8(5,236)
      v.setUint32(6,offset,true)
      return v
    },
    async writeValueWithResponse(buf) {
      if (buf[0]===1) {
        assert.equal(new DataView(buf.buffer).getUint32(1,true),data.length)
        phase=1
      } else if (buf[0]===3) {
        assert.equal(offset,data.length)
        phase=bad ? 5 : 4
      } else await this.writeValueWithoutResponse(buf)
    },
    async writeValueWithoutResponse(buf) {
      if (stop && offset>65536) throw Error('disconnected')
      if (loss && offset>65536) {loss=false;return}
      if (new DataView(buf.buffer).getUint32(1,true)===offset) {
        received.set(buf.subarray(5),offset)
        offset+=buf.length-5
      }
    }
  }
}

const ok=device(true)
let last=0
await transfer(ok,data,n=>{assert(n>=last);last=n},()=>{})
assert.equal(last,100)
assert.equal(ok.state,4)
assert.deepEqual(ok.result,data)
const interrupted = device(false,true)
await assert.rejects(transfer(interrupted,data,()=>{},()=>assert.fail()),/disconnected/)
assert.equal(interrupted.state,1)
await assert.rejects(transfer(device(false,false,true),data,()=>{},()=>{}),/signature/)
await assert.rejects(readUpdate({readValue:async()=>new DataView(new ArrayBuffer(12))}),/incompatible/)
console.log('OTA: packet loss, disconnect, signature rejection and completed transfer OK')
