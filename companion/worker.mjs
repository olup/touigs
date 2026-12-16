// Expose only this project's two release assets, without sending client headers to GitHub.
const releases = 'https://github.com/olup/touigs/releases/'
export default {
  async fetch(request) {
    const path = new URL(request.url).pathname
    const latest = path === '/updates/latest'
    const match = /^\/updates\/(v\d{1,3}\.\d{1,3}\.\d{1,3})$/.exec(path)
    if (request.method !== 'GET' || (!latest && !match)) return new Response(null,{status:404})
    const asset = latest ? 'latest/download/touigs.json' : 'download/' + match[1] + '/touigs.ota'
    const response = await fetch(releases + asset, {
      redirect: 'follow', headers: {'User-Agent':'Touigs-Companion'},
      cf: {cacheEverything:true,cacheTtlByStatus:{'200-299':latest ? 60 : 86400,'400-599':0}}
    })
    if (!response.ok) return new Response(null,{status:502})
    return new Response(response.body,{headers:{
      'Content-Type':latest ? 'application/json' : 'application/octet-stream',
      'X-Content-Type-Options':'nosniff',
      'Cache-Control':latest ? 'no-store' : 'public,max-age=86400,immutable'
    }})
  }
}
