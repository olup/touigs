import {service, clock, status, timePacket, readReport} from './protocol.mjs'

import {updateId, versionName, readUpdate, latest, download, transfer} from './update.mjs'

const $ = id => document.getElementById(id)
const stages = ['Petite pousse', 'Première branche', 'Première fleur', 'Bouquet', 'Premier fruit']
const delay = ms => new Promise(resolve => setTimeout(resolve, ms))
let current = null

function show(panel, state, message = '') {
  for (const id of ['welcome', 'pair', 'dashboard']) $(id).hidden = panel !== id
  $('notice').classList.remove('success')
  $('notice').textContent = message
  $('state').textContent = state
  $('state').dataset.on = panel === 'welcome' ? 'no' : 'yes'
}

function close(message = '') {
  const session = current
  current = null
  if (session?.device.gatt.connected) session.device.gatt.disconnect()
  $('install').hidden = $('notes').hidden = $('transfer').hidden = true
  $('disconnect').disabled = false
  $('pin').value = ''
  $('verify').disabled = $('connect').disabled = false
  $('plant').src = '/mousse-1.png'
  show('welcome', 'Déconnecté', message)
}

function fail(error) {
  const messages = {
    NotFoundError: 'Aucune boîte sélectionnée. Vérifie que le point bleu est visible et choisis Touigs dans la liste.',
    SecurityError: 'Ouvre cette page directement dans Chrome et autorise le Bluetooth.',
    version: 'Cette version du jeu est incompatible avec le tableau de bord.',
    time: 'La boîte n’a pas confirmé la bonne heure. Vérifie l’heure de ton téléphone et reconnecte-toi.'
  }
  close(messages[error.message] || messages[error.name] ||
    'Connexion interrompue. Vérifie les autorisations Bluetooth, réactive le point bleu et reconnecte-toi.')
}

async function connect() {
  $('connect').disabled = true
  show('welcome', 'Recherche…')
  let session
  try {
    const device = await navigator.bluetooth.requestDevice({filters: [{services: [service]}]})
    current = session = {device}
    device.addEventListener('gattserverdisconnected', () => {
      if (current === session && session.committing) return restart(session)
      if (current === session) close('La boîte s’est déconnectée. Maintiens les boutons rouge et vert ensemble pendant 3 secondes pour réessayer.')
    }, {once: true})
    const server = await device.gatt.connect()
    const primary = await server.getPrimaryService(service)
    session.primary = primary
    session.clock = await primary.getCharacteristic(clock)
    session.status = await primary.getCharacteristic(status)
    if (session !== current) return
    show('pair', 'Code demandé')
    $('pin').focus()
  } catch (error) {
    if (!session || session === current) fail(error)
  }
}

function render(d) {
  const image = '/mousse-' + d.stage + '.png'
  if ($('plant').getAttribute('src') !== image) $('plant').src = image
  const days = count => count + (count > 1 ? ' jours' : ' jour')
  $('stage').textContent = stages[d.stage] + ' · ' + (d.days ? days(d.days) : 'Moins d’un jour')
  $('advice').textContent = d.first ? 'Pour rencontrer Mousse, touche l’écran quand les deux yeux apparaissent. Attends le cœur pour le caresser.' :
    d.asleep ? 'Mousse dort. Pour le réveiller, caresse son visage deux fois de suite.' :
    d.hungry ? 'Mousse a faim. Ouvre le sac avec le bouton vert et choisis la baie.' :
    d.thirsty ? 'Mousse a soif. Appuie sur le bouton vert et choisis l’eau.' :
    d.tired ? 'Mousse est fatigué. Ouvre le sac avec le bouton vert, choisis le plaid et berce-le doucement.' :
    'Mousse va bien. Tu peux le caresser ou partager un petit jeu.'
  $('goal').textContent = d.nextDays ? 'Prochaine étape · ' + stages[d.stage + 1] : 'Mousse a bien grandi !'
  $('age').max = d.nextDays || 1
  $('age').value = d.nextDays ? d.days : 1
  const slots = $('visits')
  // Each heart represents one distinct day of care toward the current goal.
  if (slots.childElementCount !== d.nextCare) {
    slots.replaceChildren(...Array.from({length: d.nextCare}, () => document.createElement('i')))
    slots.dataset.goal = d.nextCare
  }
  for (const [i, heart] of Array.from(slots.children).entries())
    heart.classList.toggle('filled', i < d.care)
  $('age').hidden = !d.nextDays
  $('days').textContent = d.nextDays ? d.days + ' / ' + days(d.nextDays) : days(d.days)
  $('care').textContent = d.nextCare ? d.care + ' / ' + d.nextCare : d.care
  $('time').textContent = new Date((d.utc + d.offset * 60) * 1000).toLocaleTimeString('fr-FR',
    {timeZone:'UTC',hour:'2-digit',minute:'2-digit',second:'2-digit'})
  $('zone').textContent = Intl.DateTimeFormat().resolvedOptions().timeZone
  // Voltage bands under load, not a calibrated state-of-charge curve.
  const unknown = d.mv < 2000 || d.mv > 4500
  $('cell').hidden = unknown
  $('cell').classList.toggle('low', d.low)
  const bands = d.low ? 1 : 1 + [3700,3850,4000].filter(mv => d.mv >= mv).length
  for (const [i, bar] of Array.from($('cell').children).entries())
    bar.classList.toggle('filled', i < bands)
  $('battery').textContent = unknown ? 'Indisponible' :
    (d.low ? 'Faible · ' : '') + (d.mv / 1000).toFixed(2).replace('.', ',') + ' V'
  $('sound').textContent = d.muted ? 'Coupé' : 'Activé'
}

function restart(session) {
  if (current !== session) return
  close('Redémarrage de la boîte. Reconnecte-la pour vérifier la version et la progression de Mousse.')
}

function updateButton(session, report) {
  session.report = report
  if (!session.info || session.busy) return
  const allowed = report.mv >= 3700 && report.mv <= 4500 && !report.low
  $('install').disabled = !allowed
  $('updateInfo').textContent = session.info.tag + ' disponible. ' + (allowed ?
    'La boîte sauvegardera ta partie avant de redémarrer. Garde cette page ouverte et la boîte à proximité.' :
    'Branche la boîte et attends que la batterie atteigne 3,70 V.')
}

async function checkUpdate(session) {
  $('version').textContent = '…'
  $('updateInfo').textContent = 'Vérification des mises à jour…'
  try {
    session.link = await session.primary.getCharacteristic(updateId)
    const device = await readUpdate(session.link)
    if (session !== current) return
    session.version = device.version
    $('version').textContent = device.version ? versionName(device.version) : 'Initiale USB'
    const pending = sessionStorage.getItem('expected-' + session.device.id)
    if (pending && device.version >= Number(pending)) {
      $('notice').classList.add('success')
      $('notice').textContent = 'Mise à jour confirmée. Mousse a retrouvé sa partie.'
      sessionStorage.removeItem('expected-' + session.device.id)
    } else if (pending) {
      $('notice').textContent = 'La boîte utilise encore la version précédente. Vérifie la batterie avant de réessayer.'
    }
  } catch {
    if (session !== current) return
    $('version').textContent = 'Indisponible'
    $('updateInfo').textContent = 'Si la boîte précède les mises à jour Bluetooth, installe d’abord la version USB.'
    return
  }
  latest().then(info => {
    if (session !== current) return
    if (info.version <= session.version) {
      $('updateInfo').textContent = 'Le jeu est à jour.'
      return
    }
    $('notes').href = 'https://github.com/olup/touigs/releases/tag/' + info.tag
    $('notes').hidden = $('install').hidden = false
    session.info = info
    updateButton(session,session.report)
  }).catch(() => {
    if (session === current) $('updateInfo').textContent = 'Vérification des mises à jour indisponible.'
  })
}

async function install() {
  const session = current
  if (!session?.info || session.busy) return
  session.busy = true
  $('notice').classList.remove('success')
  $('notice').textContent = ''
  $('install').hidden = true
  $('disconnect').disabled = true
  $('updateInfo').textContent = 'Téléchargement de ' + session.info.tag + '…'
  let lock
  try {
    lock = await navigator.wakeLock?.request('screen').catch(()=>null)
    const bytes = await download(session.info)
    await session.reading
    if (session !== current) return
    $('transfer').value = 0
    $('transfer').hidden = false
    await transfer(session.link,bytes, percent => {
      if (session !== current) return
      $('transfer').value = percent
      $('updateInfo').textContent = 'Transfert Bluetooth · ' + percent + ' %. Garde cette page ouverte.'
    }, () => {
      session.committing = true
      $('updateInfo').textContent = 'Vérification de la signature et de la sauvegarde…'
      sessionStorage.setItem('expected-' + session.device.id, String(session.info.version))
    })
    restart(session)
  } catch (error) {
    if (current !== session) return
    if (session.committing && !session.device.gatt.connected) return restart(session)
    session.committing = false
    session.busy = false
    $('install').hidden = $('disconnect').disabled = false
    $('transfer').hidden = true
    $('notice').textContent = error.name === 'Error' ? error.message :
      'Transfert interrompu. Rapproche les appareils puis réessaie.'
    updateButton(session,session.report)
  } finally {
    await lock?.release().catch(()=>{})
  }
}

async function sync(event) {
  event.preventDefault()
  const session = current
  if (!session || $('verify').disabled) return
  $('verify').disabled = true
  show('pair', 'Synchronisation…')
  try {
    const packet = timePacket($('pin').value)
    await session.clock.writeValueWithResponse(packet)
    let report
    for (let i=0; i<10 && current === session; i++) {
      await delay(250)
      if (current !== session) return
      report = readReport(await session.status.readValue())
      if (report) break
    }
    if (current !== session) return
    if (!report || Math.abs(Date.now()/1000 - report.utc) > 5 || report.offset !== packet.getInt16(7,true))
      throw Error('time')
    $('pin').value = ''
    show('dashboard', 'Heure synchronisée')
    render(report)
    session.report = report
    await checkUpdate(session)
    while (current === session) {
      await delay(3000)
      if (current !== session) return
      if (session.busy) continue
      session.reading = session.status.readValue()
      const fresh = readReport(await session.reading)
      if (current === session && fresh) {
        render(fresh)
        updateButton(session,fresh)
      }
    }
  } catch (error) {
    if (current !== session) return
    if (error.message !== 'code') return fail(error)
    $('verify').disabled = false
    $('pin').value = ''
    show('pair', 'Code demandé', 'Code incorrect. Relis les chiffres affichés sur la boîte.')
    $('pin').focus()
  }
}

$('install').onclick = install
$('connect').onclick = connect
$('form').onsubmit = sync
$('cancel').onclick = $('disconnect').onclick = () => close()
window.addEventListener('pagehide', () => close())
if (!navigator.bluetooth?.requestDevice) {
  $('connect').hidden = true
  document.querySelector('.small').hidden = true
  show('welcome','Indisponible','Ce navigateur ne permet pas la connexion Bluetooth. Ouvre cette page dans Chrome sur Android ou Mac.')
}
