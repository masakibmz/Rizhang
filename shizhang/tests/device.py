"""Run review scenes over USB on an already paired development iPhone."""
import asyncio,sys,re
from pathlib import Path
from pymobiledevice3.remote.userspace_tunnel import UserspaceRsdTunnel
from pymobiledevice3.services.dvt.instruments.dvt_provider import DvtProvider
from pymobiledevice3.services.dvt.instruments.process_control import ProcessControl
from pymobiledevice3.services.dvt.instruments.screenshot import Screenshot

async def main(bundle,folder,*scenes):
    if not bundle.startswith('app.shizhang.pocketledger'):
        raise ValueError('Wrong app')
    path=Path(folder)
    path.mkdir(parents=True,exist_ok=True)
    async with UserspaceRsdTunnel(autopair=False) as rsd, DvtProvider(rsd) as dvt, ProcessControl(dvt) as app, Screenshot(dvt) as screen:
        for name in scenes:
            if not re.fullmatch(r'(light|dark)-(home|entry|calendar6?|daymovie|recordmovie|reel(end|input)?|report(pick|bar|movie|reverse|income|scroll)?|wallet(deck|lift|move|card|third|half|pull|reorder|remove)?|settings|detail|search|data|scroll|test|keyboard)|normal',name):raise ValueError(name)
            pid=await app.launch(bundle,environment={'SHIZHANG_REVIEW':name} if name!='normal' else {})
            if name.endswith(('movie','walletpull')):
                await asyncio.sleep(.85)
                start=asyncio.get_running_loop().time()
                for i in range(16):
                    if await app.process_identifier_for_bundle_identifier(bundle)!=pid:raise RuntimeError('App interrupted')
                    elapsed=asyncio.get_running_loop().time()-start
                    png=await screen.get_screenshot()
                    (path/f'{name}-{i:02d}.png').write_bytes(png)
                    print(name,i,round(elapsed,3),flush=True)
                    if elapsed>2.8:break
                continue
            await asyncio.sleep(5.5 if 'test' in name else 3.9 if 'reel' in name else 2.1)
            if not pid or await app.process_identifier_for_bundle_identifier(bundle)!=pid:
                raise RuntimeError('App exited: '+name)
            if name!='normal':
                png=await screen.get_screenshot()
                if await app.process_identifier_for_bundle_identifier(bundle)!=pid:raise RuntimeError('App interrupted')
                (path/(name+'.png')).write_bytes(png)
                print(name,len(png),flush=True)
            else:print('regular launch OK',pid)
if __name__=='__main__':
    asyncio.run(main(*sys.argv[1:]))

