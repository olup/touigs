import assert from 'node:assert/strict'
import {timePacket, readReport} from './public/protocol.mjs'

process.env.TZ = 'Europe/Paris'
const t = timePacket('1234', Date.parse('2026-03-28T15:00:00Z'))
assert.equal(t.byteLength,15)
assert.equal(t.getUint16(1,true),1234)
assert.equal(t.getInt16(7,true),60)
assert.equal(t.getUint32(9,true),Date.parse('2026-03-29T01:00:00Z')/1000)
assert.equal(t.getInt16(13,true),120)
process.env.TZ = 'Asia/Kathmandu'
const fixed = timePacket('1234', Date.parse('2026-12-01T10:00:00Z'))
assert.equal(fixed.getInt16(7,true),345)
assert.equal(fixed.getUint32(9,true),0)
const bytes = new DataView(Uint8Array.from([1,1,2,16,47,0,11,0,90,0,16,0,170,15,0,0,0,107,212,254]).buffer)
const report = readReport(bytes)
assert.deepEqual([report.stage,report.days,report.care,report.nextDays,report.nextCare,report.hungry,
  report.thirsty,report.mv,report.utc,report.offset],[2,47,11,90,16,true,false,4010,0x6b000000,-300])
bytes.setUint8(1,0)
assert.equal(readReport(bytes),null)
bytes.setUint8(1,2)
assert.throws(()=>readReport(bytes),/code/)
assert.throws(()=>readReport(new DataView(new ArrayBuffer(12))),/version/)
