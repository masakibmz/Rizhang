/* Keep the IDs 0–15 stable for existing preview entries. The label is independent of the glyph. */
const palette=['#c36439','#98704c','#3976b5','#b46a38','#7b61b6','#b26c41','#278266','#aa5979','#38837d','#4b66ac','#b95c66','#397b99','#c55242','#667085','#b08229','#2f8a91']
const library=[]
function group(name,mark,ink,details='',type=0,aliases=''){
 const items=details?details.split('|').map(pair=>{const [label,icon=mark,hints='']=pair.split(':');return {label,icon,hints}}):[]
 library.push({name,mark,color:palette[ink],items,type,aliases})
}
group('餐饮','Utensils',0,'早餐:Utensils|午餐:Utensils|晚餐:Utensils|肯德基:Sandwich:KFC 肯德基 炸鸡 汉堡 快餐|麦当劳:Sandwich:McDonalds McDonald’s 麦记 金拱门 汉堡 快餐|汉堡王:Sandwich:Burger King BK 汉堡 快餐|必胜客:Sandwich:Pizza Hut 披萨 比萨 快餐|达美乐:Sandwich:Dominos 披萨 比萨 快餐|德克士:Sandwich:Dicos 炸鸡 快餐|赛百味:Sandwich:Subway 三明治 快餐|吉野家:Sandwich:Yoshinoya 牛肉饭 快餐|海底捞:Sandwich:Haidilao 火锅|塔可钟:Sandwich:Taco Bell 墨西哥 快餐|夜宵:CookingPot|加餐:CookingPot|工作餐:BriefcaseBusiness|食堂:Building|堂食:Utensils|外卖:Bike|聚餐:Users|自助餐:LayoutGrid|快餐:Sandwich|小吃:CookingPot|火锅:Heater|烧烤:Flame|面食:Soup|西餐:Utensils|家常菜:ChefHat|餐费:ReceiptText|其他餐饮',0,'三餐 吃饭 早饭 午饭 晚饭 用餐 美团 饿了么')
group('饮品','CupSoda',1,'咖啡:Coffee|奶茶:CupSoda|茶:Leaf|果汁:Citrus|瓶装水:Droplet|牛奶:Milk|酸奶:Milk|汽水:CupSoda:快乐水 可乐|运动饮料:BottleWine|酒水:Wine|精酿啤酒:Beer|瑞幸:Coffee|星巴克:Coffee|蜜雪冰城:IceCreamCone|霸王茶姬:CupSoda|喜茶:CupSoda|沪上阿姨:CupSoda|茶百道:CupSoda',0,'饮料 茶饮')
group('交通','TramFront',2,'地铁:TramFront|公交:Bus:公交车|打车:CarTaxiFront:滴滴 出租车|骑行:Bike:共享单车|电动车:Zap|摩托车:Bike|通勤:Route|火车:TrainFront|高铁:TrainFront|长途大巴:BusFront|机票:Plane|轮渡:Ship|交通卡充值:CreditCard|代驾:SteeringWheel|顺风车:CarFront|租车:KeyRound|停车费:CircleParking|过路费:Route|加油:Fuel|充电:BatteryCharging',0,'出行 车票 乘车')
group('购物','ShoppingBag',3,'超市:ShoppingCart|便利店:Store|百货:ShoppingBag|网购:Package|日用品:SoapDispenserDroplet|家居用品:Lamp|文具:PencilRuler|箱包:Briefcase|饰品:Gem|礼品:Gift|闲鱼:Repeat|淘宝:ShoppingBag|京东:Package|拼多多:ShoppingCart|抖音商城:ShoppingBag|小红书:BookHeart|快递费:Truck|购物袋:ShoppingBag')
group('游戏','Gamepad2',4,'鸣潮:Waves:明朝 wuthering waves wuwa|绝区零:Zap:zzz zenless zone zero|燕云十六声:Sword:燕云 烟云 烟云十六声 where winds meet|无畏契约:Crosshair:瓦 瓦罗兰特 valorant|游戏购买:ShoppingCart|充值:Coins|月卡:Calendar|通行证:Ticket|皮肤:Shirt|DLC:Puzzle|主机:TvMinimal|外设:Joystick|网吧:Monitor|Steam|PlayStation|Xbox|Nintendo Switch|原神:Sparkle|星穹铁道:Orbit|王者荣耀:Crown|游戏王:Layers|明日方舟|崩坏3|无限暖暖|光遇|火影忍者手游|金铲铲之战|英雄联盟手游|和平精英|三角洲行动|决战平安京|阴阳师|我的世界|忍者必须死3|重返未来1999|尘白禁区|碧蓝航线|迷你世界|第五人格|蛋仔派对|荒野乱斗|部落冲突|穿越火线枪战王者|元梦之星|炉石传说|FC足球世界|QQ飞车|永劫无间手游|逆水寒手游|梦幻西游|恋与深空|王者万象棋|星露谷物语|其他游戏')
const seededGames=['鸣潮','绝区零','燕云十六声','无畏契约']
const gameLibrary=[...seededGames,'原神','星穹铁道','王者荣耀','游戏王',...["明日方舟","崩坏3","无限暖暖","光遇","火影忍者手游","金铲铲之战","英雄联盟手游","和平精英","三角洲行动","决战平安京","阴阳师","我的世界","忍者必须死3","重返未来1999","尘白禁区","碧蓝航线","迷你世界","第五人格","蛋仔派对","荒野乱斗","部落冲突","穿越火线枪战王者","元梦之星","炉石传说","FC足球世界","QQ飞车","永劫无间手游","逆水寒手游","梦幻西游","恋与深空","王者万象棋","星露谷物语"]]
const ownedGames=new Set(seededGames)
try{
 const savedGames=JSON.parse(localStorage.getItem('banmei.games'))
 if(Array.isArray(savedGames))for(const title of savedGames)if(gameLibrary.includes(title))ownedGames.add(title)
}catch{}
function keepGame(label){
 if(!gameLibrary.includes(label)||ownedGames.has(label))return
 ownedGames.add(label)
 try{localStorage.setItem('banmei.games',JSON.stringify([...ownedGames]))}catch{}
}
group('零食','Cookie',5,'面包:Croissant|甜品:CakeSlice|冰淇淋:IceCreamCone|饼干:Cookie|糖果:Candy|坚果:Nut|巧克力:Grid2X2|薯片:Package|蛋糕:Cake|卤味:Drumstick|夜市小吃:Store|其他零食')
group('工资','Banknote',6,'基本工资|绩效:ChartNoAxesCombined|年终奖:Trophy|奖金:Medal|加班费:Clock|提成:Percent|津贴:BadgeJapaneseYen|补发工资|劳务费:BriefcaseBusiness',1,'薪资 薪水')
group('娱乐','Clapperboard',7,'电影:Film|演唱会:MicVocal|展览:PanelsTopLeft|演出:Drama|音乐节:Music|KTV:Mic|桌游:Dices|剧本杀:Drama|密室:Key|上网:Wifi|模型:Box|手办:ToyBrick|潮玩:Puzzle|摄影:Camera|直播:Radio|打赏:Gift|乐器:Guitar|游乐园:FerrisWheel|酒吧:Martini|棋牌:Club|其他娱乐')
group('居家','House',8,'房租:KeyRound|房贷:Landmark|物业:Building2|水费:Droplet|电费:Zap|燃气:Flame|暖气:Heater|水电煤:Gauge|家政:BrushCleaning|房屋维修:Wrench|装修:PaintRoller|家具:Armchair|家电:Refrigerator|床上用品:BedDouble|厨具:CookingPot|家居装饰:Lamp|搬家:Truck|押金:Vault',0,'住房 生活缴费 租房')
group('数码','Laptop',9,'手机:Smartphone|电脑:Monitor|平板:Tablet|显示器:Monitor|键盘:Keyboard|鼠标:Mouse|主机硬件:Cpu|耳机:Headphones|音响:Speaker|相机:Camera|镜头:Aperture|充电器:Plug|充电宝:BatteryCharging|存储设备:HardDrive|路由器:Router|智能手表:Watch|智能家居:HouseWifi|手机配件:Cable|维修:Wrench|延保:ShieldCheck',0,'电器数码 电子产品')
group('人情','Gift',10,'请客:Utensils|送礼:Gift|礼金:Mail|份子钱:HeartHandshake|孝敬长辈:Heart|生日:Cake|约会:Heart|婚礼:HeartHandshake|亲友往来:Users|公益捐款:HandHeart|探望:Flower2|节日礼物:Gift',0,'请客送礼 礼物')
group('学习','BookOpen',11,'书籍:Book|电子书:BookOpenText|课程:Presentation|网课:MonitorPlay|考试:NotebookPen|学费:GraduationCap|教材:BookCopy|文具:Pencil|打印复印:Printer|培训:School|语言学习:Languages|论文资料:Files|证书:Award|自习室:LibraryBig',0,'教育 书店 考证')
group('收红包','MailOpen',12,'收红包:MailOpen|压岁钱:Gift|礼金:Gift|节日红包:PartyPopper|朋友红包:Heart',1)
group('其他','Ellipsis',13,'临时支出:Receipt|遗失:CircleHelp|杂费:FileText|未分类:Tags|差额调整:Scale',0,'其它')
group('理财','ChartNoAxesCombined',14,'股票:ChartCandlestick|基金:ChartPie|债券:ScrollText|分红:Coins|利息:Percent|公积金:Landmark|投资费用:Receipt|贵金属:Gem|其他收益:Wallet',2,'股票基金')
group('旅行','Luggage',15,'机票:Plane|火车票:TrainFront|签证:BookUser|酒店:Hotel|民宿:House|门票:Ticket|本地交通:Bus|租车:Car|旅行团:Flag|纪念品:Gift|行李寄存:Luggage|旅行保险:Shield|游轮:Ship|露营:Tent',0,'旅游 度假')
const providers={
 '对话与搜索':'ChatGPT:@openai:openai gpt plus pro go open ai|Claude:@claude:anthropic claude pro max 克劳德|Gemini:@gemini:google ai plus pro ultra neon 谷歌|Grok:@grok:xai supergrok|Perplexity:@perplexity:pplx|Microsoft Copilot:@copilot:微软|Poe:@poe|Kimi:@kimi:月之暗面 moonshot|豆包:@doubao:字节 doubao|千问:@qwen:qwen 通义 阿里|智谱清言:@qingyan:glm 智谱|腾讯元宝:@yuanbao:混元|文小言:@wenxin:文心一言 百度|讯飞星火:@spark|MiniMax:@minimax:海螺|DeepSeek:@deepseek:深度求索|Mistral:@mistral:le chat|Monica:@monica',
 '编程与开发':'Cursor:@cursor|GitHub Copilot:@githubcopilot|Claude Code:@claudecode:anthropic|Codex:@codex:openai|Kimi Code:@kimi|Windsurf:@windsurf|Trae:@trae:字节|Qoder:@qoder|通义灵码:@qwen|智谱 Coding Plan:@zhipu:glm|Kiro:@kiro|CodeBuddy:@codebuddy|Replit:@replit|Lovable:@lovable|v0:@v0:vercel|Devin:@devin|Antigravity:@antigravity:谷歌 google|OpenCode:@opencode|JetBrains AI:CodeXml',
 '图片与设计':'Midjourney:@midjourney:mj|即梦 AI:@jimeng:即梦 jimeng|Adobe Firefly:@adobefirefly|DALL·E:@dalle:openai|Ideogram:@ideogram|FLUX:@flux|Krea:@krea|Recraft:@recraft|Lovart:@lovart|ComfyUI:@comfyui|LiblibAI:Image|Canva AI:Palette|纳米香蕉:@nanobanana:nano banana',
 '视频与音乐':'可灵 AI:@kling:快手 kling|Runway:@runway|海螺 AI:@hailuo|Pika:@pika|Luma:@luma|Sora:@sora:openai|Vidu:@vidu|Google Veo:@gemini|剪映 AI:@capcut|Suno:@suno|Udio:@udio|ElevenLabs:@elevenlabs|Fish Audio:@fishaudio',
 '办公与自动化':'NotebookLM:@notebooklm|Notion AI:@notion|Manus:@manus|扣子:@coze:coze|Dify:@dify|秘塔 AI:Search|通义听悟:@qwen|DeepL:@deepl|Gamma:Presentation|WPS AI:FilePen|飞书 AI:Bot|其他 AI 服务:Bot',
 '更多平台':'OpenAI:@openai|Anthropic:@anthropic|OpenRouter:@openrouter|xAI:@xai|硅基流动:@siliconcloud|阿里云百炼:@bailian|火山方舟:@volcengine|智谱:@zhipu|Moonshot:@moonshot|腾讯云:@tencentcloud|百度千帆:@baiducloud|Azure OpenAI:@azure|AWS Bedrock:@bedrock|Together AI:@together|Groq:@groq'
}
group('AI 订阅','Bot',4,Object.values(providers).join('|'),0,'AI订阅 人工智能 大模型 AI会员')
group('会员订阅','BadgeCheck',9,'Apple One:@apple|iCloud+:@apple|Apple Music:@apple|App Store:@apple|Apple TV+:@apple|Spotify:Music|网易云音乐:Music|QQ 音乐:Music2|酷狗音乐:Music|腾讯视频:Tv|爱奇艺:Play|优酷:MonitorPlay|哔哩哔哩:@bilibili:b站 bilibili 大会员|芒果 TV:Tv|抖音:Video|YouTube Premium:TvMinimalPlay|Netflix:Tv|Disney+:Film|QQ 会员:MessageCircle|微信读书:BookOpen|知乎盐选:BookOpenText|喜马拉雅:Headphones|百度网盘:Cloud|夸克网盘:Cloud|阿里云盘:Cloud|Google One:@google|OneDrive:@microsoft|Dropbox:Folder|Microsoft 365:@microsoft|WPS:Files|Adobe:@adobe|Figma:@figma|剪映:@capcut|Notion:@notion|美团会员:Bike|饿了么会员:Bike|京东 PLUS:ShoppingCart|88VIP:ShoppingBag|山姆:Store|Costco:Store|其他订阅',0,'付费会员 视频 音乐 软件 网盘')
group('医疗','HeartPulse',10,'挂号:Hospital|门诊:Stethoscope|买药:Pill|体检:ClipboardPlus|住院:Bed|牙科:Smile|眼科:Eye|配眼镜:Glasses|疫苗:Syringe|心理咨询:Brain|康复训练:Activity|保健品:PillBottle|医疗器械:Thermometer|医保:ShieldPlus')
library.length++ // ID 19 is retired. Keep later category and custom IDs stable.
group('生鲜','Carrot',6,'水果:Apple|蔬菜:Carrot|肉类:Beef|水产:Fish|乳制品:Milk|蛋类:Egg|豆制品:Bean|米面粮油:Wheat|调味品:CookingPot|速冻食品:Snowflake|菜市场:Store|生鲜配送:Truck|厨房:ChefHat',0,'买菜 食材')
group('外卖','Bike',0,'美团:Bike|饿了么:Bike|淘宝闪购:ShoppingBag|京东外卖:Truck|外卖配送费:Package|打包费:PackageOpen|跑腿:Footprints|商家直送:Store')
group('日用品','SoapDispenserDroplet',8,'纸品:Scroll|洗护用品:Bath|清洁用品:SprayCan|收纳整理:Boxes|厨房用品:CookingPot|洗衣用品:WashingMachine|个人护理:Heart|家居小物:LampDesk|五金工具:Wrench')
group('衣饰','Shirt',7,'衣服:Shirt|鞋子:Footprints|包包:ShoppingBag|首饰:Gem|手表:Watch|帽子:Shirt|内衣:Shirt|配饰:Sparkle|洗衣:WashingMachine|裁缝:Scissors|运动服:Dumbbell',0,'服饰 衣物 穿搭')
group('美妆','Sparkles',10,'护肤:Heart|彩妆:Palette|香水:SprayCan|面膜:Smile|理发:Scissors|美甲:Hand|美容:Sparkle|洗浴:Bath|按摩:Hand|脱毛:Scissors|医美:Syringe')
group('通讯','Wifi',9,'话费:Phone|流量:Signal|宽带:Router|网费:Wifi|手机套餐:Smartphone|国际漫游:Globe|副卡:CardSim|短信费:MessageSquare|有线电视:Tv|卫星通信:Satellite',0,'话费网费 网络')
group('宠物','PawPrint',1,'宠物粮:Bone|罐头零食:Fish|猫砂:Box|玩具:Balloon|猫咪:Cat|狗狗:Dog|看病:Stethoscope|疫苗驱虫:Syringe|用品:ShoppingBag|洗护:Bath|寄养:House|领养:Heart')
group('运动','Dumbbell',6,'健身房:Dumbbell|私教:PersonStanding|跑步:Footprints|骑行:Bike|游泳:Waves|瑜伽:HeartPulse|球类:Volleyball|滑雪:Snowflake|户外:Mountain|运动装备:Backpack|场地费:MapPin|赛事:Trophy')
group('汽车','CarFront',2,'购车:Car|加油:Fuel|充电:PlugZap|停车:CircleParking|过路费:Route|保养:Wrench|维修:Settings|车险:Shield|洗车:Droplets|年检:ClipboardCheck|违章:TriangleAlert|车贷:Landmark|配件:Cog|代驾:Key')
group('键盘','Keyboard',9,'套件:Box|轴体:SquareMousePointer|键帽:Keyboard|定位板:Layers|PCB:CircuitBoard|外壳:Box|线材:Cable|卫星轴:SlidersHorizontal|润滑工具:Droplet|改装:Wrench|客制化服务:Hammer')
group('兴趣','Palette',4,'模型:Box|游戏王:Layers|手办:ToyBrick|绘画:Paintbrush|文创:PenTool|积木:Blocks|摄影:Camera|胶片:Film|收藏:Archive|乐器:Music|绿植:Sprout|手工:Scissors|钓鱼:Fish|桌游:Dices')
group('育儿','Baby',3,'奶粉:Milk|纸尿裤:Package|玩具:ToyBrick|童装:Shirt|辅食:Apple|托育:House|早教:BookOpen|学杂费:School|兴趣班:Palette|亲子活动:Heart|儿童医疗:Hospital|零用钱:Coins')
group('办公','BriefcaseBusiness',11,'办公用品:Paperclip|差旅:Plane|招待:Utensils|打印:Printer|寄件:Package|工位:Monitor|会议:Presentation|培训:School|垫付:Receipt|设备采购:Laptop|软件授权:AppWindow')
group('开发服务','CloudCog',9,'服务器:Server|域名:Globe|云存储:Cloud|数据库:Database|CDN:Network|开发者账号:CodeXml|Apple Developer:@apple|GitHub:@github|Vercel:@vercel|Cloudflare:@cloudflare|AWS:@aws|阿里云:@alibabacloud|腾讯云:@tencentcloud|Google Cloud:@googlecloud|短信服务:MessageSquare|邮件服务:Mail|代理服务:Globe')
group('金融费用','Landmark',14,'信用卡年费:CreditCard|分期手续费:Percent|贷款利息:Percent|转账费:ArrowRightLeft|服务费:Receipt|汇兑费:Globe|白条费用:Receipt|花呗费用:Receipt|账户管理费:Wallet|交易佣金:ChartCandlestick')
group('保险','ShieldCheck',2,'医疗险:ShieldPlus|重疾险:HeartPulse|意外险:Shield|寿险:Heart|家财险:House|车险:Car|社会保险:Building2|养老保险:HandHeart|旅行险:Luggage')
group('发红包','Mail',12,'发红包:Mail|过年红包:Mail|生日红包:Cake|结婚红包:Heart|群红包:Users|节日红包:PartyPopper',0,'红包 发红包')
group('生活服务','Wrench',8,'快递:Package|跑腿:Footprints|维修:Wrench|洗衣:WashingMachine|家政:BrushCleaning|证件:IdCard|办事费用:Landmark|税费:Receipt|罚款:TriangleAlert|其他服务:Handshake')
group('外快','BriefcaseBusiness',6,'兼职:Clock|自由职业:Laptop|稿费:PenLine|设计:Palette|咨询:MessagesSquare|接单:ClipboardCheck|佣金:Percent|直播收入:Radio|劳务报酬:Banknote|其他外快',1,'副业')
group('生活费','Wallet',11,'家人给付:Users|每月零用钱:Coins|生活补贴:Receipt|助学金:GraduationCap',1)
group('二手','Repeat',2,'闲鱼:Repeat|转转:RotateCcw|回收:Recycle|旧物出售:Package',1,'闲鱼')
group('报销','ReceiptText',8,'差旅报销:Luggage|餐补:Utensils|交通费:Bus|公司报销:Building|医疗报销:Hospital|个人垫付:Wallet',1)
group('经营','Store',3,'营业收入:Store|货款:Package|服务收入:Handshake|租金:House|版权收益:Copyright|平台结算:Monitor|其他经营',1)
group('福利','Gift',10,'社保:ShieldCheck|公积金:Landmark|补贴:HandCoins|节日福利:Gift|奖学金:GraduationCap|奖金:Trophy|养老金:Heart',1)
group('返利','BadgePercent',4,'购物返利:ShoppingBag|银行奖励:CreditCard|积分兑换:Ticket|活动奖励:Medal|优惠返现:Coins',1)
group('收款','QrCode',6,'亲友转入:Users|AA 收款:Split|代付收回:HandCoins|礼物:Gift|其他收款:Coins',1)
group('其他收入','CirclePlus',6,'意外收入:PartyPopper|其他收益:Coins|差额调整:Scale|未分类:Tags',1,'其它')

const customKey='banmei.customCategories.v1'
const brandColors={openai:'#186f61',claude:'#c65f3b',claudecode:'#c65f3b',gemini:'#3377da',grok:'#273041',cursor:'#333c49',doubao:'#406fc0',perplexity:'#097982',qwen:'#6554d0',deepseek:'#3868e7',kimi:'#2a55cd',copilot:'#336bc5',kling:'#25826d',jimeng:'#2877bc',suno:'#bb485b',notion:'#485268',youtube:'#c93e40',githubcopilot:'#414b63'}
const customMarks=['Tags','Heart','Utensils','CupSoda','Coffee','ShoppingCart','Shirt','Gift','TramFront','CarFront','House','Wifi','Laptop','Keyboard','Smartphone','Gamepad2','Camera','Film','Music','Headphones','Bot','Braces','Cloud','BadgeCheck','BookOpen','PenLine','PawPrint','Baby','Dumbbell','Luggage','HeartPulse','Wallet','Banknote','Coins','Landmark','BriefcaseBusiness','Store','Clock','Gem']
let customItems=[]
function applyCustom({c,label,icon,type}){
 if(!label||!customMarks.includes(icon))return
 if(c===-1){library.push({name:label,mark:icon,type,color:palette[library.length%palette.length],items:[],aliases:''})}
 else if(library[c])library[c].items.push({label,icon,hints:''})
}
try{
 const data=JSON.parse(localStorage.getItem(customKey))
 if(Array.isArray(data)){customItems=data.map(it=>it.c===19?{...it,c:16}:it);customItems.forEach(applyCustom)}
}catch{}
const cats=library.map(g=>g.name)
const spend=[0,1,2,3,5,7,4,16,17,9,8,20,18,10],income=[6,38,12,39,14,40,41,42,43,44,45,46]
const serviceGroups=Object.entries(providers).map(([title,values])=>({title,items:values.split('|').map(v=>v.split(':')[0])}))
function itemFor(c,sub){
 const items=library[c]?.items
 if(!items||!sub)return
 const match=items.find(v=>v.label===sub)
 if(match)return match
 const alias={冰美式:'咖啡',拿铁:'咖啡',柠檬茶:'茶',电影票:'电影',公交车:'公交',车票:'火车票',书店:'书籍',礼物:'送礼'}
 return alias[sub]&&items.find(v=>v.label===alias[sub])
}
function glyph(mark,tone){
 const brand=mark.startsWith('@'),id=brand?'logo-'+mark.slice(1):mark
 const color=brand?brandColors[mark.slice(1)]||tone:tone
 return `<span class="obj${brand?' brand':''}" aria-hidden="true" style="--inkTone:${color}"><svg viewBox="0 0 24 24"><use href="categories.svg#${id}"/></svg></span>`
}
function categoryIcon(c,sub){
 if(c===-1)return glyph('ArrowRightLeft',palette[2])
 const g=library[c]||library[13]
 const item=itemFor(c,sub)
 return logoFor(item?.label||sub||g.name)||glyph(item?.icon||g.mark,g.color)
}
const recordIcon=r=>categoryIcon(r.t===2?-1:r.c,r.sub||r.title)
const itemTitle=r=>r.t===2?(r.repayment?'还款':'转账'):r.sub||r.title||cats[r.c]
function categorySlots(d){
 if(!editorOrder||editorOrder.type!==d.t)editorOrder={type:d.t,order:parentOrder(d.t,true).slice(0,14)}
 const order=editorOrder.order.slice()
 if(!order.includes(d.c))order.splice(-1,1,d.c)
 return order.map(c=>btn('cat/'+c,categoryIcon(c,d.c===c?d.sub:'')+`<span>${esc(cats[c])}</span>`,d.c===c?'sel':'')).join('')+btn('allCats',glyph('Grid2X2',palette[13])+'全部分类','allCats','全部分类')
}
function currentLabel(d){
 return d.t===2?recordIcon(d):btn('chooseSub',recordIcon(d)+`<span>${esc(d.sub||cats[d.c])}</span>`+icon('ChevronDown'),'selectedCat','选择细项，当前'+esc(d.sub||cats[d.c]))
}
let choosing=null
function exitCategories(){
 if(!choosing)return
 const {layer,under}=choosing;choosing=null
 under.inert=false;layer.style.pointerEvents='none'
 leaveSurface(layer,layer.firstElementChild,()=>layer.remove())
}
function pickCategory(c,sub=''){
 if(!library[c])return
 if(c===4)keepGame(sub)
 draft.c=c;draft.sub=sub;draft.changed=true;notePick(draft)
 const priorAccount=draft.a
 applyAccountDefault(draft)
 exitCategories()
 const panel=editorLayer?.layer||sheet
 if(draft.a!==priorAccount){
   const slot=panel.querySelector('.entryMeta .accountSelect')
   slot.outerHTML=accountChip('a',draft.a)
   revealPane(panel.querySelector('.entryMeta .accountSelect'),7)
 }
 panel.querySelector('.readout > :first-child').outerHTML=currentLabel(draft)
 panel.querySelector('.category').innerHTML=categorySlots(draft)
 anim(panel.querySelector('.readout .obj'),[{transform:'scale(.72)'},{transform:'none'}],220)
 $('#note').placeholder=c===16?'添加备注，如套餐或续费周期…':'添加备注…'
}
function catTap(c){
 if(choosing)return
 if(c===draft.c||[4,16,17].includes(c))return openCategories(c)
 pickCategory(c)
}
function openCategories(c=-1){
 if(choosing)return
 const layer=document.createElement('section')
 layer.className='catOverlay'
 layer.setAttribute('role','dialog');layer.setAttribute('aria-modal','true');layer.setAttribute('aria-label','选择分类')
 const under=editorLayer?.layer||sheet
 overlay.append(layer);under.inert=true
 choosing={layer,under,c,custom:false,term:''}
 layer.innerHTML=`<div class="chooser"><div class="grip"></div><div class="catTop"></div><div class="catSearch"></div><div class="optionsScroll"></div></div>`
 const head=layer.querySelector('.catTop'),bar=layer.querySelector('.catSearch'),area=layer.querySelector('.optionsScroll')
 const parentIds=()=>parentOrder(draft.t)
 const normalize=s=>s.trim().toLowerCase().replace(/[\s·\-_]/g,'')
 const groupBtn=i=>btn('group/'+i,categoryIcon(i)+`<span>${esc(cats[i])}</span>`,'catGroup')
 function childBtn(i,k,showParent=false){
    const g=library[i],item=g.items[k]
    return btn(`item/${i}/${k}`,categoryIcon(i,item.label)+`<span>${esc(item.label)}${showParent?`<small>${esc(g.name)}</small>`:''}</span>`+(draft.c===i&&draft.sub===item.label?icon('Check'):''),'child')
 }
 let browsing=false
 const gameEntry=label=>ownedGames.has(label)||customItems.some(v=>v.c===4&&v.label===label)
 function fill(word=''){
   const g=library[c],q=normalize(word)
   let html=''
   area.scrollTop=0
   if(browsing){
     const games=library[4].items.filter(x=>gameLibrary.includes(x.label)&&normalize(x.label+' '+x.hints).includes(q))
     html='<div class="subGrid">'+games.map(item=>{
       const k=library[4].items.indexOf(item),added=ownedGames.has(item.label)
       return btn('pin/'+k,categoryIcon(4,item.label)+'<span>'+esc(item.label)+'</span>'+icon(added?'Check':'Plus'),'child pin'+(added?' added':''),(added?'已添加':'添加')+esc(item.label))
     }).join('')+'</div>'
     if(!games.length)html='<p class="caption">没有匹配的游戏</p>'
   }else if(q){
     const candidates=c===-1?parentIds():[c]
     const hits=candidates.filter(i=>normalize(cats[i]+' '+library[i].aliases).includes(q))
     let entries=[]
     for(const i of candidates)childOrder(i,draft.t).forEach(k=>{const it=library[i].items[k]
       if(normalize(it.label+' '+it.hints).includes(q)||normalize(cats[i]+it.label).includes(q))entries.push(childBtn(i,k,c===-1))
     })
     if(hits.length)html+='<div class="groupGrid">'+hits.map(groupBtn).join('')+'</div>'
     if(entries.length)html+=`<h3>细项 · ${entries.length}</h3><div class="subGrid">${entries.join('')}</div>`
     if(!html)html='<p class="caption">没有匹配的分类</p>'
   }else if(!g){
     const groups=parentIds()
     html=`<div class="groupGrid">${groups.map(groupBtn).join('')}</div>`
   }else{
     html=btn('item/'+c+'/-1',categoryIcon(c)+`<span>只记${esc(g.name)}</span>`+(draft.c===c&&!draft.sub?icon('Check'):''),'parentOnly')
     const ranked=childOrder(c,draft.t)
     if(c===4){
       const games=ranked.filter(k=>gameEntry(g.items[k].label))
       const common=ranked.filter(k=>!games.includes(k)&&!gameLibrary.includes(g.items[k].label))
       const top=usage.enabled?common.filter(k=>usage.counts[idFor(draft.t,c,g.items[k].label)]):[]
       const leading=ranked.filter(k=>games.includes(k)||top.includes(k))
       html+='<div class="gameTitle"><h3>'+(top.length?'我的游戏与常用项':'我的游戏')+'</h3>'+btn('addGame',icon('Plus')+'添加游戏','link')+'</div><div class="subGrid">'+leading.map(k=>childBtn(c,k)).join('')+'</div>'
       html+='<h3>游戏消费</h3><div class="subGrid">'+common.filter(k=>!top.includes(k)).map(k=>childBtn(c,k)).join('')+'</div>'
     }else if(c===16){
       const frequent=usage.enabled?ranked.filter(k=>usage.counts[idFor(draft.t,c,g.items[k].label)]):[]
       if(frequent.length)html+='<h3>常用</h3><div class="subGrid">'+frequent.map(k=>childBtn(c,k)).join('')+'</div>'
       for(const section of serviceGroups){
          const indices=ranked.filter(k=>section.items.includes(g.items[k].label)&&!frequent.includes(k))
          if(indices.length)html+='<h3>'+section.title+'</h3><div class="subGrid">'+indices.map(k=>childBtn(c,k)).join('')+'</div>'
       }
       const custom=g.items.map((v,k)=>!frequent.includes(k)&&v.icon[0]!=='@'&&customItems.some(x=>x.c===c&&x.label===v.label)?childBtn(c,k):'').join('')
       if(custom)html+='<h3>自定义</h3><div class="subGrid">'+custom+'</div>'
     }else html+='<div class="subGrid">'+ranked.map(k=>childBtn(c,k)).join('')+'</div>'
   }
   area.innerHTML=html+btn('custom',icon('Plus')+(c===4?'手动添加游戏':g?'自定义细项':'自定义分类'),'newCat')
 }
 function redraw(word=''){
   choosing.custom=false
   head.innerHTML=btn(browsing?'gamesBack':c<0?'dismiss':'up',icon(c<0?'X':'ChevronLeft'),'round',browsing?'返回我的游戏':c<0?'关闭分类':'全部分类')+`<h2>${browsing?'添加游戏':c<0?(draft.t?'收入分类':'支出分类'):esc(cats[c])}</h2>`+(browsing?btn('gamesBack','完成','link'):btn(c===4?'addGame':'custom',icon('Plus'),'round',c===4?'打开游戏库':'自定义'))
   bar.innerHTML=`<div class="categoryBar"><label class="searchbar">${icon('Search')}<input aria-label="搜索分类" type="search" placeholder="${c===4?'搜索游戏…':c===16?'搜索服务商，如 Claude、即梦':'搜索分类、细项或品牌'}" autocomplete="off"></label>${browsing?btn('custom','手动添加','link'):usageSwitch(true)}</div>`
   const field=bar.querySelector('input')
   field.value=word;field.oninput=()=>fill(field.value)
   fill(word)
 }
 let selected='Tags',last=''
 function custom(){
   last=bar.querySelector('input')?.value||''
   choosing.custom=true;selected=c>=0&&customMarks.includes(library[c].mark)?library[c].mark:'Tags'
   head.innerHTML=btn('cancel',icon('ChevronLeft'),'round','取消')+`<h2>${c===4?'手动添加游戏':c>=0?'自定义细项':'自定义分类'}</h2>`+btn('submit','保存','link')
   bar.innerHTML=`<input class="customName" placeholder="输入名称" maxlength="26" aria-label="分类名称" autocomplete="off">`
   const input=bar.querySelector('input');input.value=last.trim().slice(0,26)
   area.scrollTop=0
   area.innerHTML=`<div class="markGrid">${customMarks.map((s,k)=>btn('mark/'+k,glyph(s,palette[k%palette.length]),s===selected?'selectedMark':'','选择图标 '+(k+1))).join('')}</div>`
   input.onkeydown=e=>{if(e.key==='Enter'&&!e.isComposing)submit()};input.focus({preventScroll:true})
 }
 function submit(){
    const label=bar.querySelector('input').value.trim()
    if(!label)return toast('请填写名称')
    if(c<0?parentIds().some(i=>normalize(cats[i])===normalize(label)):library[c].items.some(it=>normalize(it.label)===normalize(label)))return toast('名称已存在')
    const item={label,c,icon:selected,type:draft.t}
    try{localStorage.setItem(customKey,JSON.stringify([...customItems,item]))}catch{return toast('无法保存分类')}
    customItems.push(item);applyCustom(item)
    if(c===-1)cats.push(label)
    pickCategory(c===-1?cats.length-1:c,c===-1?'':label)
 }
 layer.addEventListener('click',e=>{
   e.stopPropagation()
   if(e.target===layer)return exitCategories()
   const [op,val,index]=e.target.closest('button')?.dataset.act?.split('/')||[]
   const i=+val,k=+index
   if(op==='usage'){switchUsage();fill(bar.querySelector('input').value);revealPane(area);return}
   if(op==='addGame'){browsing=true;redraw();revealPane(area,18);return}
   if(op==='gamesBack'){browsing=false;redraw();revealPane(area,-18);return}
   if(op==='pin'){
     const label=library[4].items[i].label
     if(ownedGames.has(label))return toast('已在我的游戏里')
     const top=area.scrollTop
     keepGame(label);fill(bar.querySelector('input').value);area.scrollTop=top;toast('已添加'+label);return
   }
   if(op==='dismiss')exitCategories()
   if(op==='group'){choosing.term=bar.querySelector('input').value;c=i;redraw();revealPane(area,18)}
   if(op==='up'){c=-1;redraw(choosing.term);revealPane(area,-18)}
   if(op==='item')pickCategory(i,k===-1?'':library[i].items[k].label)
   if(op==='custom'){custom();revealPane(area,18)}
   if(op==='cancel'){redraw(last);revealPane(area,-18)}
   if(op==='submit')submit()
   if(op==='mark'){selected=customMarks[i];for(const a of area.querySelectorAll('button'))a.classList.toggle('selectedMark',a===e.target.closest('button'))}
 })
 redraw()
 anim(layer,[{backgroundColor:'transparent'},{backgroundColor:'rgba(10,15,35,.22)'}],235)
 anim(layer.firstElementChild,[{transform:'translateY(70px)',opacity:0},{transform:'none',opacity:1}],325)
}
