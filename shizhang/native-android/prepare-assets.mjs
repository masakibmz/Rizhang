// Rebuild Android artwork from the same public catalogue as the native iPhone app.
// The output directory is isolated. No IPA, preferences, backup or device file is read.
import {mkdirSync, copyFileSync, readFileSync, writeFileSync, existsSync} from 'node:fs'
import {join, resolve} from 'node:path'
import {execFileSync} from 'node:child_process'
import {createElement} from 'react'
import {renderToStaticMarkup} from 'react-dom/server'
import {icons} from 'lucide-react'
import sharp from 'sharp'

const dest=resolve(process.argv[2]), source=join(dest,'../ios-art')
const assets=join(dest,'assets'), res=join(dest,'res')
for(const dir of [assets,join(assets,'art'),join(assets,'ui'),join(res,'raw'),join(res,'drawable-nodpi')])mkdirSync(dir,{recursive:true})
execFileSync(process.execPath,['native-ios/assets.mjs',source],{stdio:'inherit'})
const library=JSON.parse(readFileSync(join(source,'RZLibrary.json'),'utf8'))
writeFileSync(join(assets,'RZLibrary.json'),JSON.stringify(library))
const fixed=['chip.png','grain.png',...Array.from({length:8},(_,i)=>'card-'+i+'.png')]
const names=new Set([...fixed,...Object.values(library.tiles).map(s=>s+'.png'),...Object.values(library.logos).map(s=>s+'.png'),
    ...Object.values(library.bankCards).flat().map(c=>c.file),...library.cardDesigns.map(c=>c.thumb)])
// ReportGraph uses the monochrome category marks independently of the coloured tiles.
for(const mark of Object.values(library.marks)){
    if(/^[\w-]+$/.test(mark)&&existsSync(join(source,'rz-'+mark+'.png')))names.add('rz-'+mark+'.png')
}
for(const name of names){
    if(!/^[\w-]+\.(png|jpg)$/.test(name))throw new Error('Invalid artwork name')
    copyFileSync(join(source,name),join(assets,'art',name))
}
for(const item of library.cardDesigns){
    if(item.file!=='rzcover-'+item.id+'.jpg'||!/^[\w-]+$/.test(item.id))throw new Error('Invalid card ID')
    copyFileSync(join('native-ios/covers',item.file),join(assets,'art',item.file))
}
for(const f of ['lucide-license.txt','lobe-icons-license.txt'])copyFileSync(join(source,f),join(assets,f))
for(const cue of ['01-record','02-save','03-card','04-remove']){
    const name='rz-'+cue+'.wav'
    copyFileSync(join('native-ios/sounds',name),join(res,'raw',name.replaceAll('-','_')))
}
const appIcon='ios/App/App/Assets.xcassets/AppIcon.appiconset/AppIcon-512@2x.png'
await sharp(appIcon).resize(256).png().toFile(join(res,'drawable-nodpi','app_icon.png'))
await sharp(appIcon).resize(288).extend({top:72,bottom:72,left:72,right:72,extendWith:'copy'}).png().toFile(join(res,'drawable-nodpi','launcher_foreground.png'))
const glyphs=new Set(('ReceiptText CalendarDays CirclePlus ChartColumn Wallet Search Settings SlidersHorizontal ListFilter List Collapse ArrowLeft ArrowRight ArrowLeftRight ArrowUpDown ArrowUpRight ArrowDownLeft ArrowUp ArrowDown Plus Minus X Check CircleCheck ChevronLeft ChevronRight ChevronDown ChevronUp ChevronsUpDown Eye EyeOff Sunrise ScanText Mic ImagePlus Image Camera SquarePen Pencil Trash2 RotateCcw Ellipsis Calendar Clock Tag Delete Grid2X2 LayoutGrid ListChecks CircleUserRound Filter CircleArrowUp CircleArrowDown WalletCards CreditCard Landmark Banknote Coins PiggyBank Trophy Target Bell Calculator CircleDollarSign RefreshCw Undo2 Save Share2 Copy Upload Download FileSpreadsheet FileJson FileCheck2 BookOpen BookOpenCheck BookPlus BookMarked BookText Palette Paintbrush Moon Sun Monitor Smartphone Volume2 VolumeX Vibrate ArrowDownToLine ArrowUpFromLine CircleHelp Info BadgeCheck ShieldCheck SlidersVertical Cloud CloudUpload CloudDownload FolderSync ChartPie ChartNoAxesCombined TrendingUp TrendingDown Move VerticalLine ChartSpline ClipboardPaste ScanLine FileText Layers PlusCircle CheckCheck CircleAlert CalendarClock Circle EllipsisVertical SquareArrowOutUpRight GripVertical HandCoins Settings2 MessageSquare MoreHorizontal Menu ArrowUpRightFromSquare ArrowDownUp SquareStack CornerDownLeft Utensils Timer PencilLine ArrowUpCircle ArrowDownCircle AlarmClock Headphones FolderOpen Clock3 Share Inbox ClipboardCheck FileInput ArrowRightLeft Ticket RefreshCcw MoveVertical BadgeDollarSign Sparkles ArrowBigUpDash BadgePlus RotateCw MinusCircle CircleDashed Archive Wheelchair CircleX ListMusic BellRing GalleryHorizontalEnd Barcode ClipboardList').split(' '))
for(const type of library.accountTypes)glyphs.add(type[1])
for(const name of glyphs){
    const icon=icons[name]??(name==='Trash2'?icons.Trash:null)
    if(!icon)continue
    const svg=renderToStaticMarkup(createElement(icon,{size:96,strokeWidth:1.9,color:'black'}))
    await sharp(Buffer.from(svg)).png().toFile(join(assets,'ui',name+'.png'))
}
console.log('Rizhang public Android assets:',names.size,'artwork items plus',library.cardDesigns.length,'covers')
