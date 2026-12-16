export const updateId = '09e47a13-0d8c-4027-ac5a-6c8c0f12aa01'
export const versionName = n => 'v' + [n>>16, (n>>8)&255, n&255].join('.')
const errors = [
  'Le fichier a été refusé. Vérifie la version et la signature.',
  'Branche la boîte puis réessaie quand la batterie dépasse 3,70 V.',
  'Impossible de vérifier la sauvegarde. Mise à jour annulée.',
  'Écriture interrompue. La version actuelle est conservée.',
  'Mémoire insuffisante. Redémarre la boîte et réessaie.'
]
export async function readUpdate(link) {
  const view = await link.readValue()
  if (view.byteLength !== 16 || view.getUint8(0)!==1) throw Error('Protocole incompatible.')
  const state = view.getUint8(1)
  if (state >= 5) throw Error(errors[state-5] || 'La boîte a interrompu le transfert.')
  return {state, version:view.getUint16(2,true) + 65536*view.getUint8(4),
    chunk:Math.min(236,Math.max(15,view.getUint8(5))), received:view.getUint32(6,true)}
}

export async function latest() {
  const res = await fetch('/updates/latest',{cache:'no-store',signal:AbortSignal.timeout(12000)})
  if (!res.ok) throw Error('release')
  const info = await res.json()
  if (!Number.isInteger(info.version) || info.version < 1 || info.version > 0xffffff ||
      info.tag !== versionName(info.version) || !Number.isInteger(info.size) ||
      info.size <=128 || info.size > 0x640000+128 || !/^[0-9a-f]{64}$/.test(info.sha256)) throw Error('release')
  return info
}

export async function download(info) {
  const file = await fetch('/updates/' + info.tag,{signal:AbortSignal.timeout(30000)})
  if (!file.ok) throw Error('Téléchargement impossible. Vérifie ta connexion internet.')
  const data = await file.arrayBuffer()
  const sha = new Uint8Array(await crypto.subtle.digest('SHA-256',data))
  if (data.byteLength !== info.size || new DataView(data).getUint32(8,true) !== info.version ||
      Array.from(sha,n=>n.toString(16).padStart(2,'0')).join('') !== info.sha256)
    throw Error('Fichier incomplet ou modifié. Réessaie plus tard.')
  return new Uint8Array(data)
}

function packet(cmd, number, bytes = []) {
  const out = new Uint8Array(5+bytes.length)
  out[0] = cmd
  new DataView(out.buffer).setUint32(1,number,true)
  out.set(bytes,5)
  return out
}

// Never issue parallel GATT commands. After each burst the receiver decides
// which byte comes next, so a dropped write can never shift the image.
export async function transfer(link, bytes, progress, committing) {
  await link.writeValueWithResponse(packet(1,bytes.length))
  let reply = await readUpdate(link)
  let stalls = 0
  while (reply.received < bytes.length) {
    if (reply.state !== 1) throw Error('Transfert interrompu.')
    const start = reply.received
    let pos = start
    for (let i=0; i<16 && pos<bytes.length; i++) {
      const part = bytes.subarray(pos,pos+reply.chunk)
      const block = packet(2,pos,part)
      if (stalls || !link.properties.writeWithoutResponse) await link.writeValueWithResponse(block)
      else await link.writeValueWithoutResponse(block)
      pos += part.length
    }
    reply = await readUpdate(link)
    if (reply.received < start || reply.received > pos) throw Error('Position de transfert invalide.')
    stalls = reply.received === start ? stalls+1 : 0
    if (stalls > 3) throw Error('Bluetooth instable. Rapproche les deux appareils puis réessaie.')
    progress(Math.floor(100*reply.received/bytes.length))
  }
  if (reply.state !== 1 || reply.received !== bytes.length) throw Error('Transfert incomplet.')
  await link.writeValueWithResponse(Uint8Array.of(3))
  committing()
  for (let i=0;i<60;i++) {
    await new Promise(resolve=>setTimeout(resolve,300))
    const result = await readUpdate(link)
    if (result.state === 4) return
    if (![2,3].includes(result.state)) throw Error('Installation interrompue.')
  }
  throw Error('La boîte ne confirme pas le redémarrage. Vérifie la version en te reconnectant.')
}
