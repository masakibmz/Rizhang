import sharp from 'sharp'
import {join} from 'node:path'
import {tmpdir} from 'node:os'
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs'
import {fileURLToPath} from 'node:url'

const root = fileURLToPath(new URL('../',import.meta.url))
const {appName,appId} = JSON.parse(readFileSync(join(root,'capacitor.config.json'),'utf8'))
const app = process.argv[2] || join(tmpdir(),'shizhang-build-tools/package/Payload/Shizhang.app')
mkdirSync(app,{recursive:true})

// The catalog's unmasked, full resolution icon is the sole source for every build.
const master = sharp(join(root,'ios/App/App/Assets.xcassets/AppIcon.appiconset/AppIcon-512@2x.png'))
const meta = await master.metadata()
if(meta.width !== 1024 || meta.height !== 1024 || meta.hasAlpha)
  throw new Error('Expected an opaque 1024 x 1024 iPhone icon')

const icons = []
for(const pt of [60,40,29,20]){
  const stem = 'AppIcon'+pt+'x'+pt
  icons.push(stem)
  for(const scale of [2,3]){
    const png = await master.clone().resize(pt*scale).png().toBuffer()
    writeFileSync(join(app,stem+'@'+scale+'x.png'),png)
    if(pt===60 && scale===3)writeFileSync(join(root,'public/app-icon.png'),png)
  }
}
writeFileSync(join(app,'PrivacyInfo.xcprivacy'),`<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>NSPrivacyTracking</key><false/><key>NSPrivacyTrackingDomains</key><array/><key>NSPrivacyCollectedDataTypes</key><array/><key>NSPrivacyAccessedAPITypes</key><array/></dict></plist>`)
console.log(JSON.stringify({appName,appId,icons}))

