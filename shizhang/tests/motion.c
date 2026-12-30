// Standalone checks of the exact geometry functions used by the UIKit app.
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
// Keep real checks in optimized Zig builds (-O2 defines NDEBUG).
#define VERIFY_MOTION(expr) do { if(!(expr)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr);exit(2);} } while(0)
typedef struct {double x,y;} CGPoint;
typedef struct {double m11,m12,m13,m14,m21,m22,m23,m24,m31,m32,m33,m34,m41,m42,m43,m44;} CATransform3D;
static double lo(double a,double b){return a<b?a:b;}
static double hi(double a,double b){return a>b?a:b;}
#include "../native-ios/WalletLayout.h"
#include "../native-ios/ReelMotion.h"
#include "../native-ios/ReportShape.h"
#include "../native-ios/ScrollLayout.h"
#include "../native-ios/PageMotion.h"
#include "../native-ios/RecordMotion.h"
#include "../native-ios/EntryLayout.h"
#include "../native-ios/ChoiceMotion.h"
#include "../native-ios/CelebrationMotion.h"
static double rzLinear(int channel){
    double value=channel/255.;
    return value<=.04045?value/12.92:pow((value+.055)/1.055,2.4);
}
static double rzLuma(unsigned color){
    return .2126*rzLinear(color>>16)+.7152*rzLinear((color>>8)&255)+.0722*rzLinear(color&255);
}
static unsigned blend(unsigned fg,unsigned bg,double opacity){
    unsigned rgb=0;
    for(int shift=0;shift<=16;shift+=8){
        double a=(fg>>shift)&255,b=(bg>>shift)&255;
        rgb|=(unsigned)round(b+(a-b)*opacity)<<shift;
    }
    return rgb;
}
static double contrastRatio(unsigned a,unsigned b){
    double x=rzLuma(a)+.05,y=rzLuma(b)+.05;
    return hi(x,y)/lo(x,y);
}
static void checkPress(void){
    VERIFY_MOTION(RZRuleDay>0&&RZRuleDay<.115&&RZRuleNight>=.14);
    for(int dark=0;dark<=1;dark++){
        unsigned card=dark?rzPalette[RZFloating].night:rzPalette[RZCard].day;
        unsigned tool=dark?rzPalette[RZFunctionKey].night:rzPalette[RZFunctionKey].day;
        unsigned text=dark?rzPalette[RZText].night:rzPalette[RZText].day;
        unsigned caption=dark?rzPalette[RZSecondary].night:rzPalette[RZSecondary].day;
        unsigned sheet=dark?rzPalette[RZSheet].night:rzPalette[RZSheet].day;
        VERIFY_MOTION(contrastRatio(tool,card)>1.12&&contrastRatio(text,tool)>4.5);
        for(int mode=0;mode<=2;mode++){
            RZPressPose row=pressPose(RZPressRow,1,dark,mode==RZMotionStandard);
            RZPressPose key=pressPose(RZPressKey,1,dark,mode==RZMotionStandard);
            VERIFY_MOTION(row.overlay==(dark?.07:.045)&&row.scale==1&&row.alpha==1);
            VERIFY_MOTION(key.overlay==0&&key.alpha==.88&&key.scale==(mode?1:.975));
            for(int style=0;style<2;style++){
                RZPressPose rest=pressPose(style,0,dark,mode==RZMotionStandard);
                VERIFY_MOTION(rest.alpha==1&&rest.scale==1&&rest.overlay==0);
            }
            unsigned tint=dark?0xffffff:0;
            VERIFY_MOTION(contrastRatio(blend(tint,caption,row.overlay),blend(tint,card,row.overlay))>=4.5);
            VERIFY_MOTION(contrastRatio(blend(text,sheet,key.alpha),blend(tool,sheet,key.alpha))>=4.5);
            for(int i=0;i<8;i++){
                unsigned action=dark?nights[i]:accents[i],ink=dark?rzPalette[RZCanvas].night:0xffffff;
                VERIFY_MOTION(contrastRatio(ink,action)>=4.5);
                VERIFY_MOTION(contrastRatio(blend(ink,sheet,key.alpha),blend(action,sheet,key.alpha))>=4.5);
            }
        }
    }
    puts("PASS: press, release, motion-off and reduced poses, row highlights, keycap and action contrast.");
}
static void checkTokens(void){
    int paper[]={RZCanvas,RZSheet,RZCard,RZFloating,RZReceipt};
    int inks[]={RZText,RZSecondary,RZNegative,RZPositive};
    double lowest=21;
    for(int dark=0;dark<=1;dark++){
        for(int i=0;i<5;i++){
            RZColorPair surface=rzPalette[paper[i]];
            double bg=rzLuma(dark?surface.night:surface.day)+.05;
            for(int j=0;j<12;j++){
                RZColorPair pair=rzPalette[inks[j%4]];
                unsigned value=j<8?(dark?nights:accents)[j]:dark?pair.night:pair.day;
                double fg=rzLuma(value)+.05,contrast=hi(fg,bg)/lo(fg,bg);
                lowest=lo(lowest,contrast);
                VERIFY_MOTION(contrast>=4.5);
            }
        }
    }
    VERIFY_MOTION(rzLuma(rzPalette[RZCanvas].night)<rzLuma(rzPalette[RZCard].night));
    VERIFY_MOTION(rzLuma(rzPalette[RZCard].night)<rzLuma(rzPalette[RZFloating].night));
    VERIFY_MOTION(effectiveMotion(-1,0)==RZMotionStandard&&effectiveMotion(8,1)==RZMotionReduced);
    for(int mode=0;mode<=2;mode++){
        VERIFY_MOTION(effectiveMotion(mode,0)==mode);
        VERIFY_MOTION(effectiveMotion(mode,1)==(mode==2?RZMotionOff:RZMotionReduced));
        VERIFY_MOTION(motionSeconds(mode,0)==0);
    }
    VERIFY_MOTION(motionSeconds(RZMotionStandard,MotionSpec.expand)==MotionSpec.expand);
    VERIFY_MOTION(motionSeconds(RZMotionReduced,MotionSpec.expand)<=.12&&motionSeconds(RZMotionOff,1)==0);
    VERIFY_MOTION(rzEaseOut(-1)==0&&rzEaseOut(1.01)==1);
    for(long first=-72050;first<84000;first+=2300){
        long last=first;
        for(int i=0;i<=120;i++){
            long n=rzAmountAt(first,84000,rzEaseOut(i/120.));
            VERIFY_MOTION(n>=last&&n<=84000);
            VERIFY_MOTION(rzAmountAt(n,-600,0)==n&&rzAmountAt(n,-600,1)==-600);
            last=n;
        }
        VERIFY_MOTION(last==84000);
    }
    for(int width=320;width<=440;width++){
        RZReceiptColumns receipt=receiptColumns(width);
        for(int name=17;name<220;name+=17)for(int price=40;price<=320;price+=24){
            RZTimelineText t=timelineText(width,name,price,96);
            VERIFY_MOTION(t.name>0&&128+t.name+RZSpaceS<=t.priceX+.001);
            VERIFY_MOTION(fabs(t.priceX+t.price-(width-RZLineTextInset))<.001);
            if(t.note)VERIFY_MOTION(t.note>=56&&128+t.name+2*RZSpaceS+t.note<=t.priceX+.001);
            else VERIFY_MOTION(t.detail==width-RZLineTextInset-128);
            double stub=width-2*RZInset-65-114-RZSpaceS;
            double account=accountWithNoteWidth(stub,name,200);
            VERIFY_MOTION(account>0&&account<=name&&stub-account>=52);
        }
        VERIFY_MOTION(fabs(receipt.amountX+receipt.amount-(width-2*RZInset-RZPageInset))<.001);
        VERIFY_MOTION(receipt.amount>=130&&receipt.name>=54);
        for(int i=0;i<=100;i++){
            double t=i/100.;
            double right=receipt.start+receipt.name+t*(receipt.nameShift-.125*receipt.name);
            double left=receipt.amountX+t*(.27*receipt.amount-receipt.amountShift);
            VERIFY_MOTION(left-right>=RZSpaceS-.001);
        }
        for(int timeline=0;timeline<=1;timeline++){
            double available=timeline?width:width-2*RZInset;
            RZRecordColumns columns=recordColumns(available,timeline);
            VERIFY_MOTION(columns.start+columns.title+RZSpaceS<=columns.amountX+.01);
            VERIFY_MOTION(columns.amountX+columns.amount<=available-RZSpaceL+.01);
            VERIFY_MOTION(columns.amount>=95&&columns.title>=64);
        }
    }
    puts("PASS: separate name and price columns, 121 widths and 101 receipt poses.");
    printf("PASS: 120 palette pairs (minimum %.2f:1), motion defaults, Reduce Motion and off.\n",lowest);
}
static void checkCaughtCards(void){
    for(int accounts=2;accounts<=12;accounts++){
        RZWalletStack s=walletStack(318,218,810,80,accounts);
        for(int dir=-1;dir<=1;dir+=2){
            long origin=dir>0?(accounts==2?0:accounts-1):(accounts==2?1:0);
            for(int hz=60;hz<=120;hz+=30)for(int speed=-8000;speed<=8000;speed+=500){
                long target=origin+dir;
                RZWalletGlide glide=walletGlide(origin,target,speed,s.stride,1);
                double last=origin;
                int pending=1,hits=0;
                for(int frame=0;frame<hz;frame++){
                    double now=1+(double)frame/hz;
                    double position=walletGlideAt(glide,now);
                    VERIFY_MOTION(isfinite(position)&&dir*(position-last)>=-1e-8&&dir*(target-position)>=0);
                    if(pending&&walletLandingFrame(glide,now,position)){
                        double left=glide.began+glide.duration-now;
                        VERIFY_MOTION(left<=.010&&left>=-1./hz&&fabs(position-target)<=.01);
                        pending=0;hits++;
                    }
                    if(fabs(position-walletAnchor(position))>.001){
                        VERIFY_MOTION(walletLanding(s,position,position,0,target)==target);
                        double reverse=walletDrag(s,position,dir*.58*s.stride);
                        long next=walletLanding(s,position,reverse,-dir*600,target);
                        VERIFY_MOTION(next==origin||next==origin-dir);
                        VERIFY_MOTION(accounts!=2||next==origin);
                        RZWalletGlide caught=walletGlide(position,origin,-speed,s.stride,now);
                        VERIFY_MOTION(walletGlideAt(caught,now)==position&&walletGlideAt(caught,now+.75)==origin);
                    }
                    last=position;
                }
                VERIFY_MOTION(last==target&&hits==1);
            }
        }
    }
    VERIFY_MOTION(walletDetailPan((CGPoint){0,-350},100,1)&&!walletDetailPan((CGPoint){0,-350},0,0));
    RZWalletGlide glide=walletGlide(0,1,0,240,0);
    VERIFY_MOTION(!walletLandingFrame(glide,glide.duration-.011,1));
    VERIFY_MOTION(!walletLandingFrame(glide,glide.duration-.005,.98));
    VERIFY_MOTION(walletLandingFrame(glide,glide.duration-.005,.999));
    VERIFY_MOTION(walletLandingFrame(glide,glide.duration+.050,1));
    puts("PASS: caught glides, reversals, seams and one landing cue in the final 10 ms or target frame at 60/90/120 Hz.");
}
static void checkCelebration(void){
    for(int hz=60;hz<=120;hz+=30){
        long previous=0;
        for(int k=0;k<=2*hz;k++){
            double t=(double)k/hz;
            long up=savingsAmountAt(0,73027,t),down=savingsAmountAt(73027,0,t);
            VERIFY_MOTION(up>=previous&&up<=73027&&down+up==73027);
            VERIFY_MOTION(savingsProgress(up,0)==0&&savingsProgress(up,1725)<=1);
            VERIFY_MOTION(savingsProgress(up,80000)>=savingsProgress(previous,80000));
            if(t>=.48)VERIFY_MOTION(up==73027&&down==0&&savingsProgress(up,1725)==1);
            previous=up;
            for(int j=0;j<28;j++){
                RZRibbonBit bit=confettiAt(j,t-.13,215);
                VERIFY_MOTION(isfinite(bit.x)&&isfinite(bit.y)&&bit.scale>0&&bit.alpha>=0&&bit.alpha<=1);
                if(t<.13||t>1.6)VERIFY_MOTION(bit.alpha==0);
            }
        }
        VERIFY_MOTION(previous==73027);
    }
    puts("PASS: savings balance, capped progress, withdrawals and entry confetti at 60/90/120 Hz.");
}
static void checkChoiceActions(void){
    for(int width=288;width<=408;width++){
        for(int custom=0;custom<2;custom++){
            RZChoiceSize s=choiceSize(width,custom);
            VERIFY_MOTION(s.button>=50&&s.span<s.threshold);
            for(int x=-50;x<=width+80;x++){
                for(int checked=0;checked<2;checked++){
                    RZChoicePose p=choicePose(width,x,custom,checked);
                    // The icon is at 14..48, title begins at 60. Even five
                    // full-size Chinese characters fit throughout the swipe.
                    VERIFY_MOTION(p.titleWidth>=80&&60+p.titleWidth+10<=p.renameX+.001);
                    if(x>=s.span){
                        VERIFY_MOTION(p.renameX>=150);
                        double end=custom?p.deleteX+p.deleteWidth:p.renameX+s.button;
                        VERIFY_MOTION(fabs(end-(width-10))<.001);
                    }
                    if(!custom)VERIFY_MOTION(choiceDestination(width,x,-1500,custom)!=2);
                }
            }
            VERIFY_MOTION(choiceDestination(width,5,0,custom)==0);
            VERIFY_MOTION(choiceDestination(width,s.span,0,custom)==1);
            VERIFY_MOTION(choiceDestination(width,s.span,650,custom)==0);
            VERIFY_MOTION(choiceDestination(width,s.threshold,0,custom)==(custom?2:1));
        }
    }
    puts("PASS: 121 picker widths, fixed text and icon, rename, full swipe and protected rows.");
}
static void checkDirectReel(void){
    const long counts[]={1,2,3,6,7,8,60,500,12000};
    for(int n=0;n<9;n++)for(int size=75;size<=105;size+=5){
        long count=counts[n];double step=size,limit=(count-1)*step;
        for(int hz=60;hz<=120;hz+=30){
            RZReelDrag d=reelBegin(65,200,0,0,0);
            VERIFY_MOTION(reelMove(&d,65,198,.001,step,count,1)==0&&!d.moved&&!d.noTap);
            double first=reelMove(&d,65,197,.006,step,count,1);
            if(count==1){VERIFY_MOTION(first==0&&!d.moved);continue;}
            VERIFY_MOTION(first==3&&d.noTap);
            for(int k=1;k<=hz;k++){
                double t=(double)k/hz;
                double y=197-(step-4)*t;
                VERIFY_MOTION(fabs(reelMove(&d,65,y,.006+t,step,count,1)-(200-y))<1e-6);
            }
            VERIFY_MOTION(reelReleaseVelocity(d,d.time+.1,limit)==0);
            d=reelBegin(65,200,0,0,0);
            for(int k=1;k<=hz/20;k++)reelMove(&d,65,200-2600.*k/hz,k/(double)hz,step,count,1);
            double v=reelReleaseVelocity(d,d.time,limit),goal=reelDestination(d.offset,v,step,count);
            if(count<=6)VERIFY_MOTION(goal==limit);
            if(count>=6){
                reelMove(&d,65,d.lastY+.75,d.time+.005,step,count,1);
                VERIFY_MOTION(reelReleaseVelocity(d,d.time,limit)>1800);
                reelMove(&d,65,d.lastY+11,d.time+.01,step,count,1);
                VERIFY_MOTION(reelReleaseVelocity(d,d.time,limit)<-900);
            }
            RZReelDrag top=reelBegin(10,0,0,0,0);
            for(int k=1;k<=hz;k++)reelMove(&top,10,200.*k/hz,(double)k/hz,step,count,1);
            VERIFY_MOTION(fabs(top.offset-reelEdge(-200))<1e-7);
            double was=top.offset;
            VERIFY_MOTION(fabs(reelMove(&top,10,198,1.01,step,count,1)-(was+2))<1e-7);
            VERIFY_MOTION(fabs(reelMove(&top,10,180,1.02,step,count,1)-(was+20))<1e-7);
            RZReelDrag reverse=reelBegin(20,150,limit,.30,0);
            double pulled=reelMove(&reverse,20,0,.5,step,count,1);
            VERIFY_MOTION(pulled-limit<12&&pulled>limit);
            VERIFY_MOTION(fabs(reelMove(&reverse,20,4,.52,step,count,1)-(pulled-4))<1e-6);
            VERIFY_MOTION(reelReleaseVelocity(reverse,.52,limit)==0);
            for(int speed=-8000;speed<=8000;speed+=215){
                double from=limit*.45;
                goal=reelDestination(from,speed,step,count);
                VERIFY_MOTION(goal>=0&&goal<=limit&&fabs(goal/step-round(goal/step))<1e-7);
                RZReelGlide g=reelGlide(from,goal,speed,step,1);
                double last=from;
                int pulses=0,pending=round(from/step)!=round(goal/step);
                for(int k=0;k<=hz;k++){
                    double offset=reelAt(g,1+k/(double)hz);
                    if(pending&&reelLandingFrame(g,1+k/(double)hz,offset,step)){
                        VERIFY_MOTION(fabs(offset-goal)<=step*.01);
                        pending=0;pulses++;
                    }
                    VERIFY_MOTION((offset-last)*(goal-from)>=-1e-5);
                    VERIFY_MOTION(offset>=lo(from,goal)-1e-6&&offset<=hi(from,goal)+1e-6);
                    // A second finger-down during a coast preserves the displayed position.
                    RZReelDrag caught=reelBegin(50,150,offset,3,1);
                    VERIFY_MOTION(caught.noTap&&caught.offset==offset);
                    if(offset>=6)VERIFY_MOTION(fabs(reelMove(&caught,50,156,3.01,step,count,1)-(offset-6))<1e-6);
                    last=offset;
                }
                VERIFY_MOTION(last==goal);
                VERIFY_MOTION(pulses==(round(from/step)!=round(goal/step)));
            }
        }
    }
    puts("PASS: direct touch, flick, edge reversal, re-grab and exact stops at simulated 60/90/120 Hz.");
}
static void checkTransferPath(void){
    for(int h=160;h<=500;h++){
        double cy=transferRowCenter(h),side=transferIconSide(h),hit=transferButtonSide(h);
        double textH=h<210?22:27;
        VERIFY_MOTION(hit>=44&&cy-textH>0&&cy+textH<=(h-hit)*.5);
        VERIFY_MOTION(cy-side*.5>0&&17+side<(294-hit)*.5);
        VERIFY_MOTION(transferArrowAngle(0)==0&&transferArrowAngle(1)==180);
        for(int k=0;k<120;k++)VERIFY_MOTION(transferArrowAngle(k/120.)<transferArrowAngle((k+1)/120.));
    }
    puts("PASS: single direction arrow, fixed account positions and control bounds, panel heights 160-500.");
}
static void checkEntry(void){
    for(int width=320;width<=440;width++){
        RZEntryLayout layout=entryLayoutWithTools(width,640,0);
        double w=layout.w;
        VERIFY_MOTION(RZInset==16&&RZPageInset==16&&layout.pad==RZInset&&w+2*layout.pad==width);
        VERIFY_MOTION(RZInset+68+78+RZSpaceS<=width-RZInset-132);
        VERIFY_MOTION(w-2*RZAction-RZSpaceS-56>=120);
        VERIFY_MOTION(fabs(walletStack(250,w/1.605,690,80,3).width-width)<.001);
        for(int capture=0;capture<=1;capture++)for(int foreign=0;foreign<=1;foreign++){
            RZCaptureBar bar=captureBarLayout(w,foreign,capture);
            VERIFY_MOTION(bar.selector>=44&&bar.rateX==bar.selector+2*bar.tool);
            VERIFY_MOTION(capture?bar.tool>=44:!bar.tool);
            if(foreign){
                VERIFY_MOTION(!capture||bar.tool==44);
                VERIFY_MOTION(bar.rateWidth>=122&&fabs(bar.rateWidth+bar.rateX-w)<.001);
            }else VERIFY_MOTION(!bar.rateWidth&&(!capture||bar.rateX==w));
        }
        for(int available=358;available<=RZPartSheetHeight;available++){
            RZKeyFrame ok=partKeyFrame(width-2*RZInset,available,11),last=partKeyFrame(width-2*RZInset,available,14);
            VERIFY_MOTION(ok.h>=2*44+RZPartGap&&fabs(ok.y+ok.h-last.y-last.h)<.001);
            VERIFY_MOTION(ok.y+ok.h<=available&&last.x+last.w+RZPartGap<=ok.x+.001);
            for(int i=0;i<15;i++){
                RZKeyFrame f=partKeyFrame(width-2*RZInset,available,i);
                VERIFY_MOTION(f.w>=44&&f.h>=44&&f.y>=RZPartKeysY&&f.x+f.w<=width-2*RZInset+.001);
            }
        }
        for(int flag=0;flag<=108;flag+=12)for(int tags=0;tags<=500;tags+=20){
            RZEntryBadges s=entryBadges(w,flag,tags);
            VERIFY_MOTION(s.note>=63&&fabs(s.note+101+s.flag+s.tags-w)<.001);
            VERIFY_MOTION(flag?s.flag>=52:s.flag==0);
            VERIFY_MOTION(tags?s.tags>=48:s.tags==0);
        }
    }
    puts("PASS: note, flags, tags and photo target fit 121 phone widths.");
    for(long width=288;width<=408;width++){
        RZDetailGrid items=detailGrid(width);
        VERIFY_MOTION(items.cols>=3&&items.cols<=5&&items.cell>=70);
        VERIFY_MOTION(items.row-6-items.icon>=48&&items.icon>=37);
        for(int n=0;n<=400;n++){
            long bands=detailBands(items,n);
            VERIFY_MOTION(bands*items.cols>=n&&bands*items.cols-n<items.cols);
            for(int c=0;c<items.cols;c++){
                double x=8+c*items.cell;
                VERIFY_MOTION(x>=8&&x+items.cell-4<=width-7.9999);
            }
        }
    }
    puts("PASS: detail category grid and search counts 0-400 across 121 picker widths.");
    // Measurements inside the presented sheet, excluding nav and safe areas.
    const int widths[]={320,375,390,393,402,414,430,440};
    for(int i=0;i<8;i++){
        for(int height=468;height<=855;height++){
            RZEntryLayout normal=entryLayoutWithTools(widths[i],height,0);
            RZEntryLayout transfer=entryLayoutWithTools(widths[i],height,1);
            for(int move=0;move<=1;move++){
                RZEntryLayout s=move?transfer:normal;
                double top=56,bottom=34,h=top+height+bottom,end=top+s.end;
                double metaEnd=top+s.keysY-s.gap;
                RZEntryScroll up=entryScroll(h,bottom,end,metaEnd,metaEnd-140,1,0);
                VERIFY_MOTION(up.place&&up.lifted&&up.offset==149&&up.content>=h+up.offset);
                RZEntryScroll blur=entryScroll(h,bottom,end,metaEnd,metaEnd-140,0,up.lifted);
                RZEntryScroll down=entryScroll(h,bottom,end,metaEnd,h-bottom,1,up.lifted);
                VERIFY_MOTION(blur.place&&!blur.lifted&&!blur.offset&&down.place&&!down.lifted&&!down.offset);
                VERIFY_MOTION(blur.content>=end+bottom&&top+s.head-down.offset>=top);
                RZEntryScroll manual=entryScroll(h,bottom,end,metaEnd,h-bottom,0,down.lifted);
                if(manual.content>h)VERIFY_MOTION(!manual.place);
            }
            for(int key=0;key<16;key++){
                RZKeyFrame f=keyFrame(normal.w,normal.keyH,normal.keyGap,key);
                VERIFY_MOTION(f.w>=64&&f.h==normal.keyH&&f.x+f.w<=normal.w+.001);
                VERIFY_MOTION(normal.keysY+f.y+f.h<=normal.end+.001);
                if(key==15)VERIFY_MOTION(fabs(normal.keysY+f.y+f.h-normal.end)<.001);
            }
            VERIFY_MOTION(normal.end<=height+.001&&normal.grid>=116&&transfer.grid>=160);
            VERIFY_MOTION(transfer.end<=hi(height,512)+.001&&normal.keyH>=42);
            VERIFY_MOTION(normal.keysY-normal.grid-normal.head-2*(normal.meta+normal.gap)==RZEntryToolbar+normal.toolGap);
            VERIFY_MOTION(normal.toolGap>=2&&normal.gap>=5&&normal.meta>=36);
            if(height>=680)VERIFY_MOTION(normal.gap>=11&&normal.toolGap>=8&&normal.meta>=44&&normal.keyH>=52);
            VERIFY_MOTION((normal.w-85)/2>=100);
            RZEntryLayout s=normal;
            VERIFY_MOTION(s.keyH+s.keyGap>=46&&s.w==widths[i]-2*RZInset);
            if(height>=512)VERIFY_MOTION(s.grid>=160&&s.grid==transfer.grid);
            for(int n=0;n<75;n++){
                RZCategoryGrid g=entryGrid(s,n);
                VERIFY_MOTION(g.visible<=n&&g.visible>=lo(s.grid<160?9:14,n));
                VERIFY_MOTION(g.rows>=1&&g.rows<=4&&g.cellH>=49&&g.cellW>=53);
                VERIFY_MOTION(g.icon+g.caption+g.gutter+5<=g.cellH);
                VERIFY_MOTION(fabs(g.cellH*g.rows+2*g.inset-s.grid)<.001);
                VERIFY_MOTION(g.rows*g.cols>=g.visible+1&&(g.rows-1)*g.cols<g.visible+1);
                for(int k=0;k<=g.visible;k++){
                    double x=entryCellX(g,k);
                    VERIFY_MOTION(x>=g.inset&&x+g.cellW<=s.w-g.inset+.001);
                    if(k%g.cols)VERIFY_MOTION(fabs(entryCellX(g,k-1)+g.cellW-x)<.001);
                    else VERIFY_MOTION(x==g.inset);
                    double remaining=(g.cols-1-k%g.cols)*g.cellW;
                    VERIFY_MOTION(fabs(x+g.cellW+remaining-(s.w-g.inset))<.001);
                    VERIFY_MOTION(k/g.cols<g.rows);
                }
            }
            for(int dropdown=0;dropdown<2;dropdown++)for(int price=36;price<=370;price+=4){
                for(int name=15;name<500;name+=38){
                    RZReadout r=entryReadout(s,name,price,dropdown);
                    VERIFY_MOTION(r.name<=name&&r.name>=lo(name,26));
                    VERIFY_MOTION(r.icon+8+r.name+3==r.caret);
                    VERIFY_MOTION(r.caret+(dropdown?14:0)<r.amountX);
                    VERIFY_MOTION(s.w-r.amountX>=price*.34);
                }
            }
        }
    }
    RZEntryLayout tall=entryLayoutWithTools(440,810,0);
    RZCategoryGrid g=entryGrid(tall,13);
    VERIFY_MOTION(g.rows==4&&g.visible==13&&entryCellX(g,12)==g.inset);
    VERIFY_MOTION(entryCellX(g,13)==entryCellX(g,1)&&entryCellX(g,13)+g.cellW<tall.w-g.inset);
    puts("PASS: 4x4 entry keys at 8 widths x 388 heights, compact savings pad, entry headers and category grid.");
    puts("Capture layout PASS: CNY and FX actions, 44pt targets, keyboard blur and dismissal reset even when content exceeds viewport.");
}
static void checkReelWindow(void){
    for(long n=1;n<=305;n++){
        long slot[RZReelCapacity],binds=0;
        for(long i=0;i<RZReelCapacity;i++)slot[i]=-1;
        for(long k=0;k<2*n;k++){
            long selected=k<n?k:n*2-1-k;
            long a=reelWindowStart(selected,n),end=(long)lo(n,a+RZReelCapacity);
            VERIFY_MOTION(a>=0&&end<=n&&a<=selected&&end>selected);
            VERIFY_MOTION(a<=hi(0,selected-2)&&end>=lo(n,selected+3));
            for(long i=a;i<end;i++){
                long j=i%RZReelCapacity;
                if(slot[j]!=i){slot[j]=i;binds++;}
            }
            for(long i=a;i<end;i++)VERIFY_MOTION(slot[i%RZReelCapacity]==i);
            if(n<=RZReelCapacity)VERIFY_MOTION(binds==n);
        }
    }
    puts("PASS: bounded reel, no rebinding for the full six-receipt round trip.");
}
static void checkRigidFace(RZWalletStack s,RZStackPose p){
    VERIFY_MOTION(isfinite(p.dx)&&isfinite(p.center)&&p.scale>0&&p.alpha>=0&&p.alpha<=1);
    VERIFY_MOTION(p.face>=0&&p.face<=1&&isfinite(p.roll)&&isfinite(p.yaw)&&isfinite(p.pitch));
    CATransform3D m=walletMatrix(s.card,p.scale,p.pitch,p.yaw,p.roll);
    CATransform3D raw=walletRotation(s.card,p.scale,p.pitch,p.yaw,p.roll);
    // Both tangent axes retain the same length and remain perpendicular.
    double xx=raw.m11*raw.m11+raw.m12*raw.m12+raw.m13*raw.m13;
    double yy=raw.m21*raw.m21+raw.m22*raw.m22+raw.m23*raw.m23;
    double xy=raw.m11*raw.m21+raw.m12*raw.m22+raw.m13*raw.m23;
    VERIFY_MOTION(fabs(xx-p.scale*p.scale)+fabs(yy-xx)+fabs(xy)<1e-8);
    for(int x=-1;x<=1;x+=2)for(int y=-1;y<=1;y+=2){
        CGPoint pt={s.card*.8025*x,s.card*.5*y};
        CGPoint a=walletProject(m,pt),b=walletProject(raw,pt);
        VERIFY_MOTION(fabs(a.x-b.x)+fabs(a.y-b.y)<1e-7);
        VERIFY_MOTION(m.m13*pt.x+m.m23*pt.y+m.m43==0);
    }
}
static void checkAccountTurn(RZWalletStack s,RZStackPose from){
    double target=70+s.card*.5,prior=0,turn=0;
    int changes=0,back=0,raised=0;
    for(int i=0;i<=360;i++){
        double t=i/360.;
        RZWalletTurn a=walletTurnAt(from,target,t,1),quiet=walletTurnAt(from,target,t,0);
        checkRigidFace(s,a.pose);
        VERIFY_MOTION(a.reveal>=prior&&a.reveal<=1&&a.shade>=0&&a.shade<=.2);
        VERIFY_MOTION(a.retreat>=.934&&a.retreat<=1);
        VERIFY_MOTION(!quiet.back&&quiet.shade==0&&quiet.retreat==1);
        if(i==0)VERIFY_MOTION(a.pose.dx==from.dx&&a.pose.center==from.center&&a.pose.scale==from.scale);
        if(i==180)VERIFY_MOTION(a.back&&!a.reveal);
        if(i==360){
            VERIFY_MOTION(fabs(a.pose.center-target)<.0001&&fabs(a.pose.dx)<.0001&&a.pose.scale==1);
            VERIFY_MOTION(fabs(a.pose.roll)<1e-6&&a.reveal==1&&!a.back);
        }
        if(a.back!=back)changes++;
        if(a.raised!=raised){
            VERIFY_MOTION(!raised&&fabs(cos(a.pose.yaw))<.04);
            raised=a.raised;
        }
        prior=a.reveal;back=a.back;
        VERIFY_MOTION(fabs(a.pose.yaw)+1e-8>=turn);turn=fabs(a.pose.yaw);
        double rev=walletTurnDrag(1,280*(1-t),280);
        RZWalletTurn reversed=walletTurnAt(from,target,rev,1);
        VERIFY_MOTION(fabs(a.pose.yaw-reversed.pose.yaw)+fabs(a.pose.center-reversed.pose.center)<1e-7);
    }
    VERIFY_MOTION(changes==2&&raised&&fabs(turn-2*3.141592653589793)<1e-7);
    // Absolute time is shared across refresh rates. Include missed frames
    // around the edge-on handover, and a mid-return re-grab.
    for(int hz=60;hz<=120;hz+=30){
        double previous=0,lastSeen=0;
        for(int frame=0;frame<=hz;frame++){
            double now=(double)frame/hz;
            if(now>.215&&now<.33)continue;
            double at=walletElapsed(20,20+now,walletOpenSeconds);
            VERIFY_MOTION(at>=previous&&fabs(at-lo(1,now/.72))<1e-10);
            RZWalletTurn shown=walletTurnAt(from,target,at,1);
            VERIFY_MOTION(fabs(shown.pose.yaw-walletTurnAt(from,target,now/.72,1).pose.yaw)<1.e-9);
            if(at>=1){VERIFY_MOTION(lastSeen<=.720001&&now<=.72+1./hz+.00001);break;}
            previous=at;lastSeen=now;
        }
        double start=walletTurnDrag(1,90,270);
        double dt=start*walletCloseSeconds;
        VERIFY_MOTION(fabs(walletMix(start,0,walletElapsed(10,10+dt*.5,dt))-start*.5)<1e-10);
        VERIFY_MOTION(walletElapsed(1,2,walletOpenSeconds)==1&&walletElapsed(2,1,walletOpenSeconds)==0);
    }
}
static void checkWalletStep(RZWalletStack s,long start){
    // Swipe up puts the current front in the first exposed row. A downward
    // swipe brings that exact card forward again, including over the seam.
    long head=walletWrap(start,s.count);
    double up=walletDrag(s,start,-.37*s.stride);
    long next=walletStop(s,up,0,start);
    VERIFY_MOTION(next==start+1);
    for(long d=0;d<s.peers;d++){
        long i=walletSeat(s,start,d);
        VERIFY_MOTION(walletSeat(s,next,d+1)==i);
        RZStackPose old=walletPose(s,i,start,1),rest=walletPose(s,i,next,1);
        VERIFY_MOTION(rest.depth==old.depth+1&&rest.alpha==1);
        VERIFY_MOTION(fabs(rest.center-old.center+s.band)<1.e-7);
    }
    VERIFY_MOTION(walletRank(s,head,next)==1);
    VERIFY_MOTION(walletStop(s,walletDrag(s,next,.37*s.stride),0,next)==start);
    // A re-grab through the first/last seam must not animate an entire
    // revolution to get back to the displayed index.
    for(int reverse=-1;reverse<=1;reverse+=2){
        double origin=start+reverse*s.count;
        for(int step=-4;step<=4;step++){
            double held=origin+step*.1;
            long anchor=walletAnchor(held);
            VERIFY_MOTION(anchor==origin&&walletWrap(anchor,s.count)==head);
            for(int dir=-1;dir<=1;dir+=2){
                double moved=walletDrag(s,held,-dir*2*s.stride);
                long stop=walletStop(s,moved,dir*3200,anchor);
                VERIFY_MOTION(stop==anchor+dir&&fabs(stop-held)<1.5);
                VERIFY_MOTION(walletWrap(stop,s.count)==walletWrap(start+dir,s.count));
            }
        }
    }
    for(int dir=-1;dir<=1;dir+=2){
        for(int k=0;k<=90;k++){
            double p=walletDrag(s,start,-dir*k*.08*s.stride);
            VERIFY_MOTION(fabs(p-start)<=1&&dir*(p-start)>=0);
            for(int velocity=-8000;velocity<=8000;velocity+=1000){
                long dest=walletStop(s,p,velocity,start);
                VERIFY_MOTION(dest==start||dest==start+dir);
            }
            if(k)VERIFY_MOTION(walletStop(s,p,dir*8000,start)==start+dir);
        }
        VERIFY_MOTION(walletStop(s,start+dir*.1,-dir*1800,start)==start);
        VERIFY_MOTION(walletStop(s,start+dir*.01,dir*8000,start)==start);
    }
}
static void checkWalletDeal(RZWalletStack s,long from){
    for(int dir=-1;dir<=1;dir+=2){
        if(s.count==2&&(from+dir<0||from+dir>1))continue;
        long next=walletWrap(from+dir,s.count);
        VERIFY_MOTION(walletStop(s,from+dir*.1,dir*240,from)==from+dir);
        long mover=dir>0?from:next;
        double lastY=walletPose(s,mover,from,1).center;
        for(int grip=-1;grip<=1;grip++)for(int frame=0;frame<=90;frame++){
            double t=frame/90.,pos=walletDrag(s,from,-dir*t*s.stride);
            VERIFY_MOTION(fabs(pos-(from+dir*t))<1.e-7);
            VERIFY_MOTION(fabs(walletDrag(s,pos,dir*t*s.stride)-from)<1.e-7);
            RZStackPose a=walletDrawnPose(s,from,pos,1,(RZWalletPull){grip});
            RZStackPose b=walletDrawnPose(s,next,pos,1,(RZWalletPull){grip});
            RZStackPose row=dir>0?a:b;
            VERIFY_MOTION(row.depth>=0&&row.depth<=1&&row.alpha==1);
            if(frame)VERIFY_MOTION(dir*(row.center-lastY)<=1.e-7);
            lastY=row.center;
            checkRigidFace(s,a);checkRigidFace(s,b);
            VERIFY_MOTION(!a.pitch&&!a.yaw&&!b.pitch&&!b.yaw);
            if(frame==45){
                double extentA=s.card*a.scale*(1.605*cos(a.roll)+fabs(sin(a.roll)))*.5;
                double extentB=s.card*b.scale*(1.605*cos(b.roll)+fabs(sin(b.roll)))*.5;
                VERIFY_MOTION(fabs(a.dx-b.dx)>extentA+extentB&&a.alpha==1&&b.alpha==1);
            }
            int visible=0;
            for(long i=0;i<s.count;i++){
                RZStackPose pose=walletPose(s,i,pos,1);
                if(pose.alpha>0)VERIFY_MOTION(walletNearDeck(s,i,from));
                if(walletRank(s,i,from)<=s.peers&&walletRank(s,i,next)<=s.peers)
                    VERIFY_MOTION(pose.alpha==1);
                if(frame==45)VERIFY_MOTION(pose.alpha==0||pose.alpha==1);
                visible+=pose.alpha>.001;
                VERIFY_MOTION(isfinite(pose.center)&&pose.scale>0&&fabs(pose.roll)<.13);
            }
            VERIFY_MOTION(visible<=4);
        }
    }
}
static void checkBreak(void){
    double first=0,last=0;
    for(int i=0;i<RZDustCount;i++){
        RZGrain g=walletGrain(i,350);
        VERIFY_MOTION(g.delay>=0&&g.life>0&&g.delay+g.life<=1.001);
        VERIFY_MOTION(isfinite(g.dx)&&g.dy>0&&g.size>0);
        if(i<RZDustColumns)last+=g.delay;
        if(i>=RZDustCount-RZDustColumns)first+=g.delay;
    }
    VERIFY_MOTION(last-first>.4*RZDustColumns);
    RZWalletGrid grid=walletGrid(390,306);
    for(int i=1;i<=7;i++){
        RZStackPose rest=walletMiniPose(grid,i,390);
        RZStackPose early=walletGridImpact(rest,grid,.02),end=walletGridImpact(rest,grid,.415);
        if(i<3)VERIFY_MOTION(fabs(early.dx-rest.dx)+fabs(early.center-rest.center)>1);
        VERIFY_MOTION(rest.dx==end.dx&&rest.center==end.center&&rest.scale==end.scale);
        RZStackPose preview={-95,140,.31,0,0,0,1,0,1,0};
        RZStackPose gridStart=walletArrival(preview,rest,1,350,0,1);
        RZStackPose contact=walletArrival(preview,rest,1,350,walletContactSeconds,1);
        VERIFY_MOTION(gridStart.center==preview.center&&gridStart.dx==preview.dx);
        VERIFY_MOTION(contact.face==0&&cos(contact.yaw)>.999&&fabs(contact.center-rest.center)<.25);
        for(int hz=60;hz<=120;hz+=30)for(int k=0;k<=hz;k++){
            RZStackPose r=walletGridImpact(rest,grid,(double)k/hz);
            VERIFY_MOTION(isfinite(r.scale+r.dx+r.center)&&fabs(r.yaw)<=.24&&fabs(r.pitch)<=.24);
        }
    }
    CGPoint button={195,113};
    for(int j=0;j<2;j++){
        double scale=j?1:.47;
        CATransform3D m=walletMatrix(200,scale,0,0,0);
        VERIFY_MOTION(fabs(walletLowerEdge(m,200)-100*scale)<.001);
        for(int dir=-1;dir<=1;dir+=2){
            CGPoint c={195,113+dir*(walletDropRadius+100*scale)};
            VERIFY_MOTION(walletTouchesDrop(m,c,200,button,190));
            c.y+=dir;
            VERIFY_MOTION(!walletTouchesDrop(m,c,200,button,190));
            c=(CGPoint){195+dir*(95+160.5*scale),113};
            VERIFY_MOTION(walletTouchesDrop(m,c,200,button,190));
            c.x+=dir*2;
            VERIFY_MOTION(!walletTouchesDrop(m,c,200,button,190));
        }
        CGPoint miss={195+95+160.5*scale-2,113+walletDropRadius+100*scale-2};
        VERIFY_MOTION(!walletTouchesDrop(m,miss,200,button,190));
        VERIFY_MOTION(walletTouchesDrop(m,button,200,button,190));
        m=walletMatrix(200,scale,.13,-.09,.065);
        CGPoint edge=walletProject(m,(CGPoint){-138.5,-100});
        CGPoint contact={195-edge.x,113+walletDropRadius-edge.y};
        VERIFY_MOTION(walletTouchesDrop(m,contact,200,button,190));
        contact.y+=16;VERIFY_MOTION(!walletTouchesDrop(m,contact,200,button,190));
    }
    puts("PASS: edge contact, projected corners, missed pill corners, bottom-first grain release and bounded lifetimes.");
}
static void checkSurfaceWidths(void){
    VERIFY_MOTION(RZFormRow==52&&RZFormRow>=RZAction&&RZCardShadow.day<.05);
    for(int w=320;w<=440;w++){
        double card=w-2*RZInset;
        for(int available=468;available<=855;available++){
            RZEntryLayout s=entryLayoutWithTools(w,available,0);
            VERIFY_MOTION(s.grid>=116&&s.end<=available&&s.w==card);
            for(int i=0;i<16;i++){
                RZKeyFrame key=keyFrame(s.w,s.keyH,s.keyGap,i);
                VERIFY_MOTION(key.x>=0&&key.x+key.w<=card+.001&&key.w>=64);
                VERIFY_MOTION(s.keysY+key.y+key.h<=available+.001);
            }
        }
        for(int tall=0;tall<2;tall++){
            double height=round(w*(tall?2.16:1.775)),safe=tall?59:20,bottom=tall?94:49;
            RZBillLayout bill=billLayout(w,height,safe,bottom);
            VERIFY_MOTION(bill.eyeX+RZAction<=card&&bill.summaryY+bill.summaryH<bill.listY);
            VERIFY_MOTION(homeListLayout(height,bill.listY,bottom).height>=146);
            RZWalletOverview overview=walletOverview(RZPageTop,height-safe,bottom);
            RZWalletGrid g=walletGrid(w,overview.first);
            for(int i=0;i<32;i++){
                CGPoint slot=walletSlot(g,i);
                double y=slot.y-walletGridOffset(g,i,height-safe,bottom);
                VERIFY_MOTION(y-g.h*.5>=g.y-.001&&y+g.h*.5<=height-safe-bottom-15.99);
                VERIFY_MOTION(walletDestination(g,32,0,slot)==i);
            }
            for(int n=1;n<=5;n++){
                RZWalletStack stack=walletStack(overview.first,card/1.605,height-safe,bottom,n);
                for(int i=0;i<n;i++){
                    RZStackPose p=walletPose(stack,i,0,1);
                    if(!p.alpha)continue;
                    double dy=stack.card*p.scale*(cos(p.roll)+1.605*fabs(sin(p.roll)))*.5;
                    VERIFY_MOTION(p.center-dy>=overview.first&&p.center+dy<=stack.end+.001);
                }
            }
        }
    }
    puts("PASS: wallet stack and grid, summary, calendar, 52pt rows and 4x4 keys across 121 phone widths.");
}
static void checkFoldedWallet(void){
    checkBreak();
    const int phones[][4]={{320,568,20,49},{375,667,20,49},{375,812,44,83},{390,844,47,94},{402,874,62,94},{430,932,59,95},{440,956,62,94}};
    for(int k=0;k<7;k++){
        double w=phones[k][0],h=phones[k][1]-phones[k][2],b=phones[k][3];
        RZWalletOverview layout=walletOverview(RZPageTop,h,b);
        for(int controls=2;controls<=3;controls++){
            double x=pageActionsX(w)-(controls-2)*RZActionStep;
            VERIFY_MOTION(x>=RZPageInset+64+RZSpaceS&&x+(controls-1)*RZActionStep+RZAction==w-RZPageInset);
        }
        VERIFY_MOTION(RZTopCenter+RZAction*.5<RZPageTop);
        for(int alerts=0;alerts<=2;alerts++)for(int title=26;title<320;title+=9){
            RZNetHeader row=walletNetHeader(w-2*RZInset,layout,title,alerts);
            VERIFY_MOTION(row.stashW>=78&&row.stashX>=row.pad+82+row.alertW);
            VERIFY_MOTION(row.stashX+row.stashW<=w-2*RZInset-row.pad+.001);
            VERIFY_MOTION(row.netY>=row.center+14&&row.netH>=40&&row.netY+row.netH<layout.divider);
        }
        double card=(w-2*RZInset)/1.605,top=layout.first;
        VERIFY_MOTION(layout.summary>=128&&layout.summary<=142&&layout.summary-layout.divider==44);
        VERIFY_MOTION(layout.actions==layout.summary&&layout.actions+36==top-RZPageTop);
        double available=h-b-RZPageTop-16;
        double old=hi(140,lo(204,available*.285))+hi(56,lo(78,available*.105));
        VERIFY_MOTION(old>top-RZPageTop);
        if(w==440)VERIFY_MOTION(old-(top-RZPageTop)>=100);
        for(long n=0;n<=35;n++){
            RZWalletStack s=walletStack(top,card,h,b,n);
            VERIFY_MOTION(s.peers<=hi(0,lo(n-1,3))&&s.end==h-b-16);
            VERIFY_MOTION(s.stride>125&&(!s.peers||(s.band>=20&&s.band<=74)));
            if(n>=4){
                VERIFY_MOTION(s.peers==3);
                VERIFY_MOTION(s.span==walletStack(top,card,h,b,3).span);
            }
            if(n<2)VERIFY_MOTION(walletStop(s,0,301,0)==0);
            if(n==2){
                double edge=walletDrag(s,0,130);
                VERIFY_MOTION(fabs(walletEdge(s,edge))<14&&walletStop(s,edge,0,0)==0);
                VERIFY_MOTION(fabs(walletDrag(s,edge,0)-edge)<1.e-6);
            }
            if(n==7){
                for(long d=0;d<=s.peers;d++)checkAccountTurn(s,walletPose(s,walletSeat(s,0,d),0,1));
                RZStackPose mini=walletMiniPose(walletGrid(w,top),5,w);
                mini.center-=97;checkAccountTurn(s,mini);
                if(w>=390)VERIFY_MOTION(fabs(s.span-(w-2*RZInset))<1e-6&&s.peers==3&&s.band>=64);
            }
            for(long j=0;j<n;j++){
                RZStackPose front=walletPose(s,j,j,1);
                RZStackPose source={-80,top,0.31,0,0,0,1,0,1,0};
                RZStackPose initial=walletArrival(source,front,1,h*.42,0,0);
                RZStackPose landing=walletArrival(source,front,1,h*.42,walletInsertSeconds,0);
                VERIFY_MOTION(initial.center==source.center&&initial.dx==source.dx&&landing.alpha==1);
                VERIFY_MOTION(cos(walletArrival(source,front,1,h*.42,walletInsertSeconds*.5,0).yaw)<-.99);
                VERIFY_MOTION(landing.center==front.center&&landing.scale==front.scale&&landing.roll==front.roll);
                VERIFY_MOTION(front.alpha==1&&front.face==1&&front.pitch==0&&front.roll==0);
                VERIFY_MOTION(front.center>=s.top+s.span/3.21-.001&&front.center+s.span/3.21<=s.end+.001);
                int visible=0,ready=0;
                long slots[RZDealLimit];
                double before=j-3.83,after=j+.77;
                int nr=walletDealIndices(s,before,after,slots);
                VERIFY_MOTION(nr<=RZDealLimit&&nr<=n);
                for(long i=0;i<n;i++){
                    if(walletNearDeck(s,i,j))ready++;
                    if(walletPose(s,i,before,1).alpha||walletPose(s,i,after,1).alpha){
                        int hits=0;
                        for(int x=0;x<nr;x++)hits+=slots[x]==i;
                        VERIFY_MOTION(hits==1);
                    }
                    RZStackPose p=walletPose(s,i,j,1),q=walletPose(s,i,j,0);
                    VERIFY_MOTION(!q.roll&&!q.pitch&&!q.yaw&&p.alpha==q.alpha);
                    if(!p.alpha)continue;
                    visible++;checkRigidFace(s,p);
                    VERIFY_MOTION(walletSeat(s,j,(long)p.depth)==i&&walletNearDeck(s,i,j));
                    VERIFY_MOTION(p.depth==0||(p.face==0&&p.alpha==1));
                    RZStackPose inserted=walletPressed(p,walletInsertEnd-walletContactSeconds);
                    VERIFY_MOTION(inserted.center==p.center&&inserted.face==p.face&&inserted.roll==p.roll);
                    double ex=card*p.scale*(1.605*cos(p.roll)+fabs(sin(p.roll)))*.5;
                    double ey=card*p.scale*(cos(p.roll)+1.605*fabs(sin(p.roll)))*.5;
                    VERIFY_MOTION(fabs(p.dx)+ex<=w*.5&&p.center-ey>=top&&p.center+ey<=s.end+.001);
                    if(i!=j){
                        // Both ends of the printed rear heading must clear
                        // the actual rotated upper edge of its neighbour.
                        long nearer=walletSeat(s,j,(long)p.depth-1);
                        RZStackPose ahead=walletPose(s,nearer,j,1);
                        for(int side=-1;side<=1;side+=2){
                            double x=side*(card*.8025-20),y=s.heading+hi(10,s.logo*.5)-card*.5;
                            double dx=p.dx-ahead.dx+p.scale*(x*cos(p.roll)-y*sin(p.roll));
                            double dy=p.center-ahead.center+p.scale*(x*sin(p.roll)+y*cos(p.roll));
                            double clearance=-card*.5-(-dx*sin(ahead.roll)+dy*cos(ahead.roll))/ahead.scale;
                            if(clearance<0)fprintf(stderr,"width %.0f depth %.0f clearance %g side %d count %ld\n",w,p.depth,clearance,side,n);
                            VERIFY_MOTION(clearance>=0);
                        }
                    }
                }
                VERIFY_MOTION(visible==s.peers+1&&walletStop(s,j,0,j)==j&&ready<=8);
                VERIFY_MOTION(walletSortIndex(s,j+.4,j)==j);
                for(long dest=0;dest<n;dest++)VERIFY_MOTION(walletSortIndex(s,dest,j)==dest);
                if(n>=3)checkWalletStep(s,j);
                if(n==2||n==3||n==4||n==5||n==7||n==10)checkWalletDeal(s,j);
            }
        }
    }
    // The same ring permutation must drive the live preview and the saved
    // order, including reordering a front card when its array index is zero.
    for(long n=2;n<=18;n++){
        RZWalletStack s=walletStack(300,360./1.605,800,70,n);
        for(long front=0;front<n;front++){
            for(long from=0;from<=s.peers;from++)for(long to=0;to<n;to++){
                long held=walletSeat(s,front,from);
                long slot=walletFoldSlot(s,front,held,from,to);
                long focus=walletFoldFocus(s,front,to);
                VERIFY_MOTION(walletRank(s,slot,front)==to);
                VERIFY_MOTION(walletRank(s,slot,focus)<=s.peers);
                if(to<=s.peers)VERIFY_MOTION(focus==front);
                if(from==0&&to>0)VERIFY_MOTION(walletFoldSlot(s,front,front,to,from)!=held);
                for(long i=0;i<n;i++){
                    long moved=walletFoldSlot(s,front,i,from,to);
                    VERIFY_MOTION(walletFoldSlot(s,front,moved,to,from)==i);
                }
                double travel=(to-from)*s.band;
                VERIFY_MOTION(walletFoldTarget(s,from,from,0,-travel,0)==to);
                VERIFY_MOTION(walletFoldTarget(s,from,from,travel,0,0)==to);
                VERIFY_MOTION(walletFoldTarget(s,from,to,0,0,0)==from);
            }
        }
        for(long depth=1;depth<=s.peers;depth++)for(int side=-1;side<=1;side+=2){
            double lip=walletFoldBoundary(s,depth,side*s.card*.8);
            VERIFY_MOTION(lip>0&&lip<s.card);
            RZStackPose clear=walletFoldClearance(s,0,depth,s.end);
            VERIFY_MOTION(clear.alpha==1&&clear.face==1&&clear.roll==0);
            for(long d=0;d<depth;d++){
                RZStackPose q=walletPose(s,walletSeat(s,0,d),0,1);
                double corner=q.center+.5*s.card*q.scale*(side*1.605*sin(q.roll)-cos(q.roll));
                VERIFY_MOTION(clear.center+.5*s.card*clear.scale<corner);
            }
        }
    }
    VERIFY_MOTION(!walletDetailPan((CGPoint){310,5},0,0)&&!walletDetailPan((CGPoint){-310,5},0,1));
    VERIFY_MOTION(!walletDetailPan((CGPoint){10,310},32,0)&&walletDetailPan((CGPoint){0,310},0,0));
    VERIFY_MOTION(!walletTurnClose(.82,0)&&walletTurnClose(.82,900)&&walletTurnClose(.2,0)&&!walletTurnClose(.5,-800));
    for(int hz=60;hz<=120;hz+=30){
        // Compare the same half-second with and without a 100ms frame gap.
        double regular=0,v=2,missed=0,vm=2;
        for(int j=0;j<hz/2;j++)walletDamp(&regular,&v,1,1./hz,18);
        walletDamp(&missed,&vm,1,.10,18);
        for(int j=0;j<hz/2-hz/10;j++)walletDamp(&missed,&vm,1,1./hz,18);
        VERIFY_MOTION(fabs(regular-missed)+fabs(v-vm)<1e-9);
        double pitch=0,rate=0;
        for(int step=0;step<hz;step++){
            walletAngle(&pitch,&rate,step<hz/3?.14:0,1./hz);
            VERIFY_MOTION(fabs(pitch)<.17);
            CATransform3D m=walletRotation(245,1.018,pitch,-.1,.045);
            // Both tangent axes have the same length and stay perpendicular.
            VERIFY_MOTION(fabs(m.m11*m.m21+m.m12*m.m22+m.m13*m.m23)<1e-8);
            VERIFY_MOTION(fabs(m.m11*m.m11+m.m12*m.m12+m.m13*m.m13-1.018*1.018)<1e-8);
            VERIFY_MOTION(fabs(m.m21*m.m21+m.m22*m.m22+m.m23*m.m23-1.018*1.018)<1e-8);
        }
        VERIFY_MOTION(fabs(pitch)<.001);
    }
    VERIFY_MOTION(walletDropAction(1,1,1,1)==RZWalletRemove);
    VERIFY_MOTION(walletDropAction(0,1,1,1)==RZWalletCancel);
    VERIFY_MOTION(walletDropAction(1,0,1,1)==RZWalletCancel);
    VERIFY_MOTION(walletDropAction(1,0,0,0)==RZWalletCancel);
    VERIFY_MOTION(walletDropAction(1,0,0,1)==RZWalletSort);
    VERIFY_MOTION(!backIntent((CGPoint){-640,120},0,0)&&backIntent((CGPoint){640,120},1,1));
    VERIFY_MOTION(!backIntent((CGPoint){-640,120},1,1)&&!backIntent((CGPoint){640,120},1,0));
    VERIFY_MOTION(backIntent((CGPoint){640,120},0,0)&&!backIntent((CGPoint){0,0},0,0));
    VERIFY_MOTION(!backIntent((CGPoint){-640,120},1,0)&&!backIntent((CGPoint){100,600},0,0));
    VERIFY_MOTION(backComplete(110,100,390)&&!backComplete(24,50,390)&&backComplete(39,870,390));
    puts("PASS: four cards, three readable rear amounts, bounded warm area, skipped frames, opening, return, sorting and removal. 7 phones, 0-35 accounts.");
    puts("PASS: one-step wallet gestures, continuous rear order, high velocity, reversal and re-grab across the last/first seam.");
}
static void checkSheetMotion(void){
    VERIFY_MOTION(!layoutChanged(59,59.33)&&!layoutChanged(812,811.5)&&layoutChanged(34,33.4));
    VERIFY_MOTION(formContentHeight(600,812,34)==812&&formContentHeight(600,530,34)==650);
    VERIFY_MOTION(formContentHeight(600,530,0)==616);
    for(double width=320;width<=440;width++){
        for(int day=0;day<=1;day++)for(int away=0;away<=1;away++){
            RZHeaderLayout home=pageHeaderLayout(width,0,59,day,away);
            RZHeaderLayout page=pageHeaderLayout(width,59,0,day,away);
            VERIFY_MOTION(page.y==59&&home.y==page.y&&RZTopCenter*2==RZPageTop);
            VERIFY_MOTION(page.actions==home.actions&&page.actions+RZActionStep+RZAction==width-RZPageInset);
            VERIFY_MOTION(page.title>=(day?132:176)&&RZPageInset+page.title+page.week+page.today+4<=page.actions);
            VERIFY_MOTION((page.today>=44)==(day&&away)&&RZAction>=44&&RZActionStep>=RZAction);
        }
        for(int direction=-1;direction<=1;direction++){
            double length=direction?width:width*1.91;
            double dark=1,scale=0;
            for(int i=0;i<=100;i++){
                double t=i/100.,p=sheetTravel(1,t*length,length);
                RZPageDepth pose=pageDepth(p,width,direction,1);
                VERIFY_MOTION(fabs(p-1+t)<1e-6&&pose.darkness<=dark&&pose.scale>=scale);
                VERIFY_MOTION(pose.scale<=1&&pose.darkness>=0&&fabs(pose.offset)<=54);
                VERIFY_MOTION(fabs(sheetTravel(p,-t*length,length)-1)<1.e-6);
                RZPageDepth quiet=pageDepth(p,width,direction,0);
                VERIFY_MOTION(quiet.offset==0&&quiet.scale==1&&quiet.darkness==pose.darkness);
                dark=pose.darkness;scale=pose.scale;
            }
            VERIFY_MOTION(dark==0&&scale==1);
            VERIFY_MOTION(!sheetShouldClose(.85,120,length)&&sheetShouldClose(.85,920,length));
            VERIFY_MOTION(!sheetShouldClose(.25,-570,length)&&sheetShouldClose(.25,0,length));
        }
    }
    puts("PASS: subpixel tolerance, form height, right-only back intent, continuous sheet dimming, reverse travel, down drag and reduced motion.");
}
static void checkPeriodMotion(void){
    const int hz[]={60,90,120};
    for(int w=320;w<=440;w++){
        for(int dir=-1;dir<=1;dir+=2){
            VERIFY_MOTION(rzPageIntent(dir*6,dir*2500,w)==0);
            VERIFY_MOTION(rzPageIntent(dir*10,dir*240,w)==-dir);
            VERIFY_MOTION(rzPageIntent(dir*31,0,w)==-dir);
            VERIFY_MOTION(rzPageIntent(dir*35,-dir*400,w)==0);
            VERIFY_MOTION(!rzAcross((CGPoint){dir*10,24},(CGPoint){dir*240,10}));
            VERIFY_MOTION(rzAcross((CGPoint){dir*22,13},(CGPoint){0,0}));
            VERIFY_MOTION(rzAcross((CGPoint){0,0},(CGPoint){dir*560,14}));
            VERIFY_MOTION(rzPageOffset(dir*w*2,w)==dir*w);
            for(int step=0;step<=12;step++){
                double x=dir*w*step/12.,adjacent=x-dir*w;
                VERIFY_MOTION(fabs(x-adjacent)==w);
                // Rebase either panel on a re-grab. Both preserve the same
                // screen position and the two title fragments stay adjacent.
                double clip=pageActionsX(w)-2;
                VERIFY_MOTION(fabs(clip-fabs(x*clip/w-adjacent*clip/w))<1e-7);
                for(int land=0;land<=1;land++){
                    double goal=land?dir*w:0;
                    double speed=dir*(land?610:-230);
                    RZPageGlide g=rzPageGlide(x,goal,speed,w,1);
                    VERIFY_MOTION(fabs(rzPageAt(g,1)-x)<1e-7&&rzPageAt(g,2)==goal);
                    for(int k=0;k<3;k++){
                        double last=x;
                        for(int frame=1;frame<=hz[k]/2;frame++){
                            double dt=(double)frame/hz[k];
                            if(dt>.08&&dt<.16)continue;
                            double value=rzPageAt(g,1+dt);
                            VERIFY_MOTION((goal-last)*(value-last)>=-1e-7);
                            VERIFY_MOTION(fabs(value-goal)<=fabs(last-goal)+1e-7);
                            last=value;
                        }
                        VERIFY_MOTION(last==goal);
                    }
                }
            }
        }
    }
    for(int i=0;i<=180;i++){
        double t=i/180.,distance=500*(1-t);
        VERIFY_MOTION(recordFieldsOffset(710,210,t)>=distance-.001);
        VERIFY_MOTION(recordFieldsOffset(100,210,t)>=0);
    }
    puts("PASS: light flick, reversal, live adjacent dates and headings, no overshoot, interrupted frames and record clearance at 60/90/120 Hz.");
}
static void checkHomeUnderlay(void){
    const double phones[][3]={{320,568,20},{375,667,20},{375,812,44},{390,844,47},
                              {402,874,62},{430,932,59},{440,956,62}};
    for(int i=0;i<7;i++){
        double width=phones[i][0],height=phones[i][1],top=phones[i][2];
        for(double bottom=0;bottom<=110;bottom+=.5){
            RZBillLayout bill=billLayout(width,height,top,bottom);
            double y=bill.listY;
            VERIFY_MOTION(bill.reel>=148&&bill.reel<=256&&bill.summaryY>=top+RZPageTop+bill.reel+6);
            VERIFY_MOTION(bill.summaryH>=58&&bill.summaryY+bill.summaryH+8<=y);
            VERIFY_MOTION(bill.eyeX+44<=width-2*RZInset&&bill.eyeX-bill.split>=110);
            RZHomeList area=homeListLayout(height,y,bottom);
            VERIFY_MOTION(area.height>=76+70);
            VERIFY_MOTION(area.y==y+1&&fabs(area.height-hi(110,height-y-hi(bottom,80)))<1e-6);
            VERIFY_MOTION(area.underlayY>=area.y&&area.underlayY<height);
            VERIFY_MOTION(area.y+area.height>=area.underlayY+.999);
            VERIFY_MOTION(height-area.underlayY>=bottom);
        }
    }
    // A 440 pt screen with an 83 pt bottom inset exposed 82 pt of page tint.
    RZHomeList large=homeListLayout(956,62+RZPageTop+256+47,83);
    VERIFY_MOTION(large.y+large.height==956-82&&large.underlayY==956-83);
    puts("PASS: continuous list background under floating tabs, reel, summary and calendar clearance, 7 sizes and 221 bottom insets.");
}
static void checkTimelineSelection(void){
    VERIFY_MOTION(RZLineTextInset-RZMarkInset>=12);
    VERIFY_MOTION(RZLineTextInset-RZMarkInset-RZAccentX-RZAccentWidth>=7);
    VERIFY_MOTION(!timelineHasMark(-1,1)&&!timelineHasMark(0,0));
    VERIFY_MOTION(timelineHasMark(0,1)&&!timelineHasMark(1,1));
    VERIFY_MOTION(timelineHasMark(79,90)&&!timelineHasMark(80,90));
    for(long n=1;n<=RZLineLimit;n++)for(long row=0;row<n;row++){
        double y=timelineRowY(row),mid=y+RZLineHeight*.5;
        VERIFY_MOTION(y==52+row*70);
        VERIFY_MOTION(mid-RZMarkHeight*.5-y==RZMarkGap);
        VERIFY_MOTION(timelineRowY(row+1)-mid-RZMarkHeight*.5==RZMarkGap);
        for(double height=110;height<=530;height+=21){
            double limit=hi(0,timelineRowY(n)+12-height);
            for(int i=0;i<=6;i++){
                double offset=timelineOffset(row,limit*i/6,height,limit);
                VERIFY_MOTION(offset>=0&&offset<=limit);
                VERIFY_MOTION(y>=offset&&y+RZLineHeight<=offset+height);
            }
        }
    }
    puts("PASS: day selection centered with symmetric margins, unclipped at either scroll edge, empty/filter/80-row limits.");
}
static void checkReportScrolling(void){
    for(long w=320;w<=440;w++){
        RZMonthTools t=monthTools(w);
        VERIFY_MOTION(t.scopeWidth>=88&&t.chartWidth>=88);
        double card=w-2*RZPageInset;
        VERIFY_MOTION(t.scopeX>=RZPageInset+64+RZSpaceS&&t.chartX>=t.scopeX+t.scopeWidth+RZSpaceS);
        VERIFY_MOTION(t.chartX+t.chartWidth==w-RZPageInset);
        VERIFY_MOTION(t.nav>=RZInset+132&&t.nav+3*RZAction<=card);
        VERIFY_MOTION(t.graphWidth+16==card&&t.graphHeight+RZReportPeriod+8==t.cardHeight);
        RZRankColumns col=reportRankColumns(card-2*RZInset);
        VERIFY_MOTION(col.textX>42&&col.name>=76&&col.price>=100&&col.track>100);
        VERIFY_MOTION(col.textX+col.name+6<=col.priceX+.001&&col.priceX+col.price<=card-2*RZInset-17);
        VERIFY_MOTION(col.textX+col.track+8<=col.percentX&&col.percentX+51==card-2*RZInset-18);
        for(int active=0;active<2;active++){
            RZFilterLayout f=billFilterLayout(w,active);
            VERIFY_MOTION(f.all>=140&&f.all+RZAction+8<=f.filter&&f.span>=44&&f.filter+f.span==w-RZInset);
        }
        RZCalendarTools tools=calendarTools(w);
        VERIFY_MOTION(tools.margin==16&&tools.detail>=44&&tools.chooser>=60);
        VERIFY_MOTION(tools.detail-tools.heading>=30);
        VERIFY_MOTION(tools.margin+tools.detail+RZSpaceS+tools.chooser+RZSpaceM<=tools.nav);
        VERIFY_MOTION(tools.nav+3*RZAction==w-tools.margin);
        for(int text=46;text<=500;text+=25)for(int value=48;value<=280;value+=14){
            RZDetailHeading heading=reportHeading(card,text,value);
            VERIFY_MOTION(heading.title>0&&heading.amount>0);
            VERIFY_MOTION(heading.x>=RZPageInset+heading.title+9);
            VERIFY_MOTION(heading.x+heading.amount<=card-RZPageInset-RZAction-9);
        }
        for(int cases=0;cases<4;cases++){
            double h=t.graphHeight-RZPlotTop-RZPlotBottom,low=cases&1?-700:0,high=cases&2?3650:0;
            RZBarScale y=reportScale(t.graphWidth,h,12,low,high);
            VERIFY_MOTION(y.zero>=0&&y.zero<=h+.0001);
            for(int m=0;m<12;m++){
                double value=m%2?low:high,x=y.pitch*(m+.5);
                RZBarFrame bar=reportBarFrame(y,value);
                VERIFY_MOTION(x-y.width*.5>=0&&x+y.width*.5<=t.graphWidth&&y.width>0);
                VERIFY_MOTION(bar.height>0&&bar.y>=0&&bar.y+bar.height<=h+.0001);
                if(value>0)VERIFY_MOTION(fabs(bar.y+bar.height-y.zero)<1e-7);
                if(value<0)VERIFY_MOTION(fabs(bar.y-y.zero)<1e-7);
                VERIFY_MOTION(reportColumn(t.graphWidth,x,12)==m);
            }
        }
    }
    puts("PASS: monthly and annual toolbar targets, calendar menu, long totals, all 12 months and negative bars at 121 widths.");
    for(long w=320;w<=440;w++)for(long weeks=4;weeks<=6;weeks++)for(int both=0;both<2;both++){
        double cell=(w-2*RZInset)/7.-3;
        for(int h=160;h<=540;h++){
            RZCalendarRows r=calendarRows(h,cell,weeks,both,1);
            RZCalendarRows simple=calendarRows(h,cell,weeks,both,0);
            VERIFY_MOTION(!simple.side&&simple.numberY>=0&&simple.numberY+simple.number<simple.amountY);
            VERIFY_MOTION(simple.amountY+simple.line*(1+both)<=simple.height-2);
            VERIFY_MOTION(simple.scroll?simple.content-h>=48:simple.content==h);
            if(h>=304)VERIFY_MOTION(!simple.scroll);
            VERIFY_MOTION(r.content>=h&&r.height*weeks<=r.content+.0001);
            VERIFY_MOTION(r.scroll?r.content-h>=40:r.content==h);
            VERIFY_MOTION(r.side>=14&&2*r.side+2<=cell&&r.iconY>=r.number);
            VERIFY_MOTION(r.iconY+r.side<r.amountY&&r.amountY+r.line*(1+both)<=r.height-2);
            if(h>=352)VERIFY_MOTION(!r.scroll);
        }
    }
    puts("PASS: four to six calendar weeks, single/dual figures, fixed headings and no tiny scrolling remainder at 121 widths.");
    const double screens[][4]={{320,568,20,49},{375,667,20,49},{375,812,44,83},
                                {393,852,59,94},{402,874,62,94},{430,932,59,95},{440,956,62,94}};
    for(int i=0;i<7;i++){
        double w=screens[i][0],h=screens[i][1],top=screens[i][2],bottom=screens[i][3];
        RZViewport full=rzViewport(h,top,0),page=rzViewport(h,top,1);
        VERIFY_MOTION(full.y==0&&full.top==top&&full.height==h);
        VERIFY_MOTION(page.y==top&&page.top==0&&page.y+page.height==h);
        double start=RZReportHeading+monthTools(w).cardHeight+RZReportSummary+2*RZSpaceM;
        for(int n=0;n<=24;n++){
            double end=start+RZSectionHeight+n*RZRankHeight+RZSpaceS,limit=hi(0,end+bottom+16-page.height);
            VERIFY_MOTION(page.y+end-limit<=h-bottom-16+.001);
            double focus=lo(limit,reportDetailsOffset(start));
            VERIFY_MOTION(start-focus>=RZReportHeading+5.99);
        }
        RZWalletGrid g=walletGrid(w,top+RZPageTop+128);
        RZWalletGrid v=walletGrid(w,RZPageTop+128);
        for(int j=0;j<15;j++){
            CGPoint a=walletSlot(g,j),b=walletSlot(v,j);
            VERIFY_MOTION(fabs(a.y-b.y-page.y)<.001&&fabs(a.x-b.x)<.001);
            VERIFY_MOTION(walletDestination(v,15,j,(CGPoint){a.x,a.y-page.y})==j);
        }
    }
    for(int dx=-24;dx<=24;dx++)for(int dy=-24;dy<=24;dy++){
        CGPoint d={dx,dy},v={dx*50,dy*50},zero={0,0};
        if(abs(dx)<=abs(dy))VERIFY_MOTION(!reportHorizontalDrag(d,v));
        if(abs(dx)>2*abs(dy))VERIFY_MOTION(reportHorizontalDrag(d,v));
        VERIFY_MOTION(reportHorizontalDrag(d,v)==reportHorizontalDrag(zero,v));
    }
    VERIFY_MOTION(!reportHorizontalDrag((CGPoint){9,-12},(CGPoint){240,-10}));
    puts("PASS: safe scrolling, single report header, reachable rows, wallet coordinates and pan directions.");
}
static void checkSearchAndSmallSlices(void){
    for(int width=320;width<=440;width++){
        for(int text=12;text<=270;text++){
            RZSearchColumns c=searchColumns(width,text);
            VERIFY_MOTION(c.count>=90&&RZInset+c.count+RZSpaceS<=c.captionX+.001);
            VERIFY_MOTION(c.captionX+44<c.valueX&&c.valueWidth>=64);
            VERIFY_MOTION(fabs(c.valueX+c.valueWidth-(width-RZInset))<.001);
        }
        RZRibbon ring=rzProject(monthTools(width).graphWidth,monthTools(width).graphHeight,0,0,30,160,0);
        VERIFY_MOTION(!rzSeamScale(ring,.00001)&&!rzSeamScale(ring,.002));
        VERIFY_MOTION(rzSeamScale(ring,.1)==1);
        double previous=0;
        for(int j=1;j<=500;j++){
            double seam=rzSeamScale(ring,j*.0001);
            VERIFY_MOTION(seam>=previous&&seam<=1);
            previous=seam;
        }
        VERIFY_MOTION(!rzSeamScale(rzFlat(0,0,20,120),.01));
    }
    puts("PASS: search count, label and amount gutters at 121 widths, proportional seams for tiny ring and bar shares.");
}
static void checkChartTiming(void){
    for(int hz=60;hz<=120;hz+=30){
        double dt=1./hz;
        for(int dest=0;dest<=1;dest++){
            RZChartMotion start={1-dest,0},m=start;
            int n=0;
            while(m.position!=dest&&n<hz){
                m=rzAdvanceChart(m,dest,dt);
                RZChartMotion ideal=rzAdvanceChart(start,dest,++n*dt);
                VERIFY_MOTION(fabs(m.position-ideal.position)<1e-9);
            }
            VERIFY_MOTION(m.position==dest&&m.velocity==0);
            VERIFY_MOTION(n*dt>=.53&&n*dt<=.56);
            for(int frame=1;frame<n;frame++){
                m=rzAdvanceChart(start,dest,frame*dt);
                RZChartMotion turn=rzAdvanceChart(m,1-dest,0);
                VERIFY_MOTION(turn.position==m.position&&turn.velocity==m.velocity);
                for(int k=0;k<hz;k++){
                    // Reverse twice, first mid-flight, then during the return.
                    RZChartMotion next=rzAdvanceChart(m,k<3?1-dest:dest,dt);
                    VERIFY_MOTION(next.position>=0&&next.position<=1&&fabs(next.velocity)<=1.900001);
                    VERIFY_MOTION(fabs(next.position-m.position)<=1.9*dt+1e-8);
                    if(next.position>0&&next.position<1)
                        VERIFY_MOTION(fabs(next.velocity-m.velocity)<=76*dt+1e-8);
                    m=next;
                }
                VERIFY_MOTION(m.position==dest&&m.velocity==0);
            }
        }
    }
    for(int j=0;j<=1000;j++){
        double t=.001*j;
        RZChartPose filled=rzChartPose(t,0);
        if(j)VERIFY_MOTION(filled.unroll>=rzChartPose(t-.001,0).unroll);
        if(j==400)VERIFY_MOTION(filled.unroll>.4&&filled.unroll<.6&&!filled.dial);
        RZChartPose empty=rzChartPose(t,1);
        VERIFY_MOTION(hi(empty.dial,empty.guides)>.1);
        for(int count=6;count<=12;count+=6)for(int gap=0;gap<count;gap++){
            double rise=rzColumnRise(t,gap,count,1,(RZRibbon){0},0,0);
            VERIFY_MOTION(rise>=0&&rise<=1);
            if(!j||j==1000)VERIFY_MOTION(rise==(j==1000));
        }
    }
    puts("PASS: chart round trips and interruptions at 60/90/120 Hz, empty months.");
}
static void checkChartGeometry(double width,int count){
    double w=monthTools(width).graphWidth,h=monthTools(width).graphHeight,scale=h/280;
    RZBarScale axis=reportScale(w,h-RZPlotTop-RZPlotBottom,count,-1,3000);
    double bw=axis.width;
    for(int c=0;c<count;c++)for(int tall=0;tall<4;tall++){
        double x=w*(c+.5)/count,bh=tall==1?h-104:tall==2?3:6,previous[12]={0};
        double y=tall==3?RZPlotTop+bh*.5:h-40-bh*.5;
        for(int j=0;j<=1000;j++){
            double t=.001*j;
            RZChartPose pose=rzChartPose(t,0);
            RZRibbon s=rzProject(w,h,x,y,bw,bh,pose.unroll);
            double lift=6.8*scale*(1-pose.unroll),depth=2.4*scale*(1-pose.unroll);
            VERIFY_MOTION(s.length>s.bend*(s.edge+.18*lift));
            VERIFY_MOTION(!pose.labels||pose.unroll==1);
            for(int col=0;col<count;col++){
                double cx=w*(col+.5)/count;
                double rise=rzColumnRise(t,col-c,count,0,s,cx,bw);
                VERIFY_MOTION(rise>=previous[col]-1e-9&&rise<=1);
                if(rise>0&&col!=c)VERIFY_MOTION(hi(s.left-cx,cx-s.right)>=bw*.5+lift);
                if(j==1000)VERIFY_MOTION(rise==1);
                previous[col]=rise;
            }
            for(int i=0;i<=60;i++)for(int side=-1;side<=1;side+=2){
                double offset=side>0?s.edge+lift:-s.edge-.18*lift;
                CGPoint a=rzAt(s,i/60.,offset);
                VERIFY_MOTION(a.x>=0&&a.x<=w&&a.y>=0&&a.y+depth<=h);
                if(!j)VERIFY_MOTION(fabs(hypot(a.x-w*.5,a.y-h*.5)-102*scale-offset)<1e-6);
                if(j==1000)VERIFY_MOTION(fabs(a.x-(x-side*bw*.5))<.001&&fabs(a.y-(y+(.5-i/60.)*bh))<.001);
            }
        }
    }
}
int main(void){
    checkTokens();checkPress();checkCaughtCards();checkCelebration();
    checkSheetMotion();
    checkSurfaceWidths();checkFoldedWallet();
    checkPeriodMotion();
    checkHomeUnderlay();
    checkTimelineSelection();
    checkReportScrolling();checkSearchAndSmallSlices();checkChartTiming();
    checkEntry();checkTransferPath();checkReelWindow();checkChoiceActions();checkDirectReel();
    VERIFY_MOTION(recordDuration(0,1)==.500&&recordDuration(1,0)==.420);
    for(int i=0;i<3;i++){
        CGPoint a={30+i*145.,720-i*48.},b={220,130+i*55.};
        CGPoint first=recordPosition(a,b,0,i),end=recordPosition(a,b,1,i);
        VERIFY_MOTION(fabs(first.x-a.x)+fabs(first.y-a.y)<1e-7);
        VERIFY_MOTION(fabs(end.x-b.x)+fabs(end.y-b.y)<1e-7);
        for(int n=0;n<=100;n++){
            double at=n/100.,prev=at;
            for(int k=0;k<=120;k++){
                double f=recordEase(k/120.);
                double returning=at*(1-f),cancelled=at+(1-at)*f;
                VERIFY_MOTION(returning<=prev+1e-8&&returning>=0&&cancelled>=at&&cancelled<=1);
                prev=returning;
            }
            VERIFY_MOTION(fabs(prev)<1e-7);
        }
    }
    puts("PASS: record positions, entry and return timing, 101 partial-swipe offsets.");
    const double phones[][4]={{320,568,20,49},{375,812,44,83},{390,844,47,94},{402,874,62,94},{430,932,59,95},{440,956,62,94}};
    for(int p=0;p<6;p++){
        double width=phones[p][0],height=phones[p][1],top=phones[p][2],bottom=phones[p][3];
        for(int n=2;n<=31;n++){
            RZWalletGrid g=walletGrid(width,top+walletOverview(RZPageTop,height-top,bottom).first);
            VERIFY_MOTION(g.h>=84 && g.w>130);
            VERIFY_MOTION(fabs(g.w/g.h-1.605)<.00001);
            VERIFY_MOTION(fabs(walletSlot(g,0).x-g.w*.5-RZInset)<.001);
            VERIFY_MOTION(fabs(walletSlot(g,1).x+g.w*.5-width+RZInset)<.001);
            double end=walletSlot(g,n-1).y+g.h*.5;
            double offset=walletGridOffset(g,n-1,height,bottom);
            VERIFY_MOTION(end-offset<=height-bottom-15.99);
            for(int active=0;active<n;active++){
                double y=walletGridOffset(g,active,height,bottom);
                double center=walletSlot(g,active).y-y;
                VERIFY_MOTION(y>=0&&y<=offset);
                VERIFY_MOTION(center-g.h*.5>=g.y-.001&&center+g.h*.5<=height-bottom-15.99);
                // Open on the last row, scroll, then collapse: the overview
                // and toggle must stay at the same screen coordinates.
                for(int frame=0;frame<=24;frame++){
                    double scroll=y*walletEase(frame/24.);
                    VERIFY_MOTION(walletHeaderOffset(g,scroll,height,bottom)-scroll==0);
                }
                if(n==7&&active==6&&width==440)VERIFY_MOTION(y==0);
                if(n==9&&active==8&&width==440)VERIFY_MOTION(y>0);
            }
            VERIFY_MOTION(!walletPinsHeader(g,g.y+g.h-1,0));
            for(int i=0;i<n;i++)for(int j=0;j<n;j++){
                CGPoint a=walletSlot(g,i),b=walletSlot(g,j);
                VERIFY_MOTION(a.x-g.w*.5>=RZInset-.001&&a.x+g.w*.5<=width-RZInset+.001);
                VERIFY_MOTION(i==j||fabs(a.x-b.x)>=g.w+g.gap-.00001||fabs(a.y-b.y)>=g.h+g.gap-.00001);
                VERIFY_MOTION(walletDestination(g,n,i,b)==j);
                long used[31]={0};
                for(int k=0;k<n;k++){
                    long v=walletNeighbor(k,i,j);VERIFY_MOTION(v>=0&&v<n);VERIFY_MOTION(!used[v]++);
                }
            }
        }
        checkChartGeometry(width,6);checkChartGeometry(width,12);
    }
    for(int n=1;n<300;n++)for(int v=-5000;v<5000;v+=43){
        double step=102.45,now=step*(n-1)*.4;
        double y=reelTarget(now,now+v,step,n);
        VERIFY_MOTION(y>=0&&y<=(n-1)*step&&fabs(round(y/step)-y/step)<1e-6);
        VERIFY_MOTION(reelTarget(0,-1000,step,n)==0);
        VERIFY_MOTION(reelTarget((n-1)*step,100000,step,n)==(n-1)*step);
        VERIFY_MOTION(fabs(reelEdge(v))<12);
    }
    puts("PASS: 6 phone sizes, 2-31 cards, every reorder, 432,432 graph frames with 6/12 bars, finite reel and edge damping.");
}
