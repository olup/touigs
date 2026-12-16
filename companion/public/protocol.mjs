export const service = '09e47a10-0d8c-4027-ac5a-6c8c0f12aa01'
export const clock = '09e47a11-0d8c-4027-ac5a-6c8c0f12aa01'
export const status = '09e47a12-0d8c-4027-ac5a-6c8c0f12aa01'

export function timePacket(code, now = Date.now()) {
  const utc = Math.floor(now / 1000)
  const offset = t => -new Date(t * 1000).getTimezoneOffset()
  const current = offset(utc)
  const packet = new DataView(new ArrayBuffer(15))
  packet.setUint8(0, 1)
  packet.setUint16(1, Number(code), true)
  packet.setUint32(3, utc, true)
  packet.setInt16(7, current, true)
  // Find the next clock change in the phone's time zone to the nearest second.
  for (let day = 1; day <= 370; day++) {
    let high = utc + day * 86400
    if (offset(high) === current) continue
    let low = high - 86400
    while (high - low > 1) {
      const mid = Math.floor((high + low) / 2)
      if (offset(mid) === current) low = mid
      else high = mid
    }
    packet.setUint32(9, high, true)
    packet.setInt16(13, offset(high), true)
    break
  }
  return packet
}

export function readReport(view) {
  if (view.byteLength !== 20 || view.getUint8(0) !== 1) throw Error('version')
  const result = view.getUint8(1)
  if (result === 0) return null
  if (result === 2) throw Error('code')
  const stage = view.getUint8(2)
  if (result !== 1 || stage > 4) throw Error('version')
  const flags = view.getUint8(3)
  const u16 = i => view.getUint16(i, true)
  return {stage, muted: !!(flags & 1), asleep: !!(flags & 2), low: !!(flags & 4),
    first: !!(flags & 8), hungry: !!(flags & 16), thirsty: !!(flags & 32), tired: !!(flags & 64),
    days: u16(4), care: u16(6), nextDays: u16(8), nextCare: u16(10),
    mv: u16(12), utc: view.getUint32(14, true), offset: view.getInt16(18, true)}
}
