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
#include "../native-ios/RecordMotion.h"
#include "../native-ios/EntryLayout.h"
#include "../native-ios/ChoiceMotion.h"
#include "../native-ios/CelebrationMotion.h"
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
                for(int k=0;k<=hz;k++){
                    double offset=reelAt(g,1+k/(double)hz);
                    VERIFY_MOTION((offset-last)*(goal-from)>=-1e-5);
                    VERIFY_MOTION(offset>=lo(from,goal)-1e-6&&offset<=hi(from,goal)+1e-6);
                    // A second finger-down during a coast preserves the displayed position.
                    RZReelDrag caught=reelBegin(50,150,offset,3,1);
                    VERIFY_MOTION(caught.noTap&&caught.offset==offset);
                    if(offset>=6)VERIFY_MOTION(fabs(reelMove(&caught,50,156,3.01,step,count,1)-(offset-6))<1e-6);
                    last=offset;
                }
                VERIFY_MOTION(last==goal);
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
            RZEntryLayout s=entryLayout(widths[i],height);
            VERIFY_MOTION(s.end<=height+.001&&s.keysY>s.head+s.grid+2*s.meta);
            VERIFY_MOTION(s.keyH>=42&&s.keyH+s.keyGap>=46&&s.w>=290);
            if(height>=690)VERIFY_MOTION(s.grid>=height*.5);
            for(int n=0;n<75;n++){
                RZCategoryGrid g=entryGrid(s,n);
                VERIFY_MOTION(g.visible<=n&&g.visible>=lo(14,n));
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
    RZEntryLayout tall=entryLayout(440,810);
    RZCategoryGrid g=entryGrid(tall,13);
    VERIFY_MOTION(g.rows==4&&g.visible==13&&entryCellX(g,12)==g.inset);
    VERIFY_MOTION(entryCellX(g,13)==entryCellX(g,1)&&entryCellX(g,13)+g.cellW<tall.w-g.inset);
    puts("PASS: one-slot All, left aligned last row, entry headers and keypad, 8 widths x 388 heights.");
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
static void checkWalletDepth(RZWalletStack s,long j){
    for(int sign=-1;sign<=1;sign+=2)for(int grip=-1;grip<=1;grip++){
        RZWalletPull pull={sign==1?j:j+1,grip};
        for(int k=0;k<=24;k++){
            double pos=j+k/24.,right=-999,left=999;
            for(long index=j;index<=j+1;index++){
                RZStackPose c=walletDrawnPose(s,index,pos,1,pull);
                CATransform3D face=walletMatrix(s.card,c.scale,c.pitch,c.yaw,c.roll);
                CATransform3D raw=walletRotation(s.card,c.scale,c.pitch,c.yaw,c.roll);
                VERIFY_MOTION(!c.pitch&&!c.yaw&&face.m14==0&&face.m24==0);
                VERIFY_MOTION(fabs(c.roll)<.24);
                double ratio=(1.605*s.card*face.m11)/(s.card*face.m22);
                VERIFY_MOTION(fabs(ratio-1.605)<.00001);
                if(index==pos)VERIFY_MOTION(c.roll==0&&c.yaw==0&&c.pitch==0&&c.face==1);
                for(int x=-1;x<=1;x+=2)for(int y=-1;y<=1;y+=2){
                    CGPoint point={.8025*s.card*x,.5*s.card*y};
                    CGPoint projected=walletProject(face,point),corner=walletProject(raw,point);
                    VERIFY_MOTION(fabs(projected.x-corner.x)<1e-8&&fabs(projected.y-corner.y)<1e-8);
                    VERIFY_MOTION(face.m13*point.x+face.m23*point.y+face.m43==0);
                    if(k==0||k==24)VERIFY_MOTION(fabs(projected.x+c.dx)<=s.width*.5);
                    if(k==12)for(int arc=0;arc<=24;arc++){
                        // Compare the real rounded outlines, not the
                        // clipped-off tips of their enclosing rectangles.
                        double t=arc*3.141592653589793/48;
                        CGPoint rim={point.x-x*22*(1-cos(t)),point.y-y*22*(1-sin(t))};
                        double edge=c.dx+walletProject(face,rim).x;
                        if(index==j)right=hi(right,edge);else left=lo(left,edge);
                    }
                }
            }
            if(k==12)VERIFY_MOTION(left-right>0);
        }
    }
}
static void checkFoldedWallet(void){
    const int phones[][4]={{320,568,20,49},{375,667,20,49},{375,812,44,83},{390,844,47,94},{402,874,62,94},{430,932,59,95},{440,956,62,94}};
    for(int k=0;k<7;k++){
        double w=phones[k][0],h=phones[k][1]-phones[k][2],b=phones[k][3];
        double card=(w-38)/1.605,extra=savingsSpace(h,b,card);
        RZWalletStack empty=walletStack(RZPageTop+128+extra,card,h,b,0);
        VERIFY_MOTION(!empty.peers&&!empty.band&&empty.end==h-b-16);
        VERIFY_MOTION(walletDrag(empty,0,400)==0&&walletStop(empty,0,-700)==0);
        for(long n=1;n<=35;n++){
            RZWalletStack s=walletStack(RZPageTop+128+extra,card,h,b,n);
            VERIFY_MOTION(s.peers>=0&&s.peers<=2&&s.peers<n&&s.end==h-b-16);
            if(n>3){
                RZWalletStack three=walletStack(RZPageTop+128+extra,card,h,b,3);
                VERIFY_MOTION(s.top==three.top&&s.band==three.band&&s.span==three.span);
            }
            VERIFY_MOTION(s.stride>125&&(!s.peers||(s.band>=40&&s.band<=74)));
            VERIFY_MOTION(fabs(walletEdge(s,walletDrag(s,0,500)))<14);
            if(n>1){
                double edge=walletDrag(s,0,110);
                VERIFY_MOTION(fabs(walletDrag(s,edge,0)-edge)<1e-6);
                VERIFY_MOTION(fabs(walletEdge(s,walletDrag(s,edge,-2))-walletEdge(s,edge)+2)<1e-6);
                VERIFY_MOTION(fabs(walletDrag(s,edge,27)-walletDrag(s,0,137))<1e-6);
            }
            VERIFY_MOTION(walletDrag(s,0,3000)<=0&&walletDrag(s,n-1,-3000)>=n-1);
            VERIFY_MOTION(walletStop(s,0,-900)==0&&walletStop(s,n-1,900)==n-1);
            for(int j=0;j<n;j++){
                RZStackPose front=walletPose(s,j,j,1);
                VERIFY_MOTION(front.alpha==1&&front.face==1&&front.pitch==0&&front.roll==0);
                VERIFY_MOTION(front.center>=s.top+s.span/3.21-.0001&&front.center+s.span/3.21<=s.end+.0001);
                int visible=0;
                for(long i=0;i<n;i++)visible+=walletPose(s,i,j,1).alpha>0;
                VERIFY_MOTION(visible==s.peers+1);
                VERIFY_MOTION(walletStop(s,j,0)==j);
                if(n<=9&&j+1<n)checkWalletDepth(s,j);
                VERIFY_MOTION(walletSortIndex(s,j+.4,j)==j);
                for(long dest=0;dest<n;dest++){
                    VERIFY_MOTION(walletSortIndex(s,dest,j)==dest);
                }
                if(j+1>=n)continue;
                VERIFY_MOTION(walletStop(s,j+.35,500)==j+1);
                VERIFY_MOTION(walletStop(s,j+.66,-500)==j);
                for(int f=0;f<=120;f++){
                    double t=f/120.,p=walletDrag(s,j,-s.stride*t);
                    VERIFY_MOTION(fabs(p-(j+t))<1e-6);
                    VERIFY_MOTION(fabs(walletDrag(s,j+1,s.stride*(1-t))-p)<1e-6);
                    for(long i=(long)hi(0,j-5);i<n&&i<=j+6;i++){
                        RZStackPose c=walletPose(s,i,p,1);
                        if(f==60)VERIFY_MOTION(c.alpha==0||c.alpha==1);
                        if(c.alpha<.00001)continue;
                        VERIFY_MOTION(c.alpha<=1&&c.face<=1&&c.face>=0);
                        VERIFY_MOTION(isfinite(c.dx)&&isfinite(c.center)&&c.scale>0);
                        RZStackPose quiet=walletPose(s,i,p,0);
                        VERIFY_MOTION(quiet.pitch==0&&quiet.roll==0&&quiet.yaw==0);
                        if(i==round(p))VERIFY_MOTION(quiet.alpha==1);
                    }
                }
            }
        }
    }
    for(int hz=60;hz<=120;hz+=30){
        for(int dir=-1;dir<=1;dir+=2){
            RZDeckMotion coast={5,dir*8,5+dir*3};
            for(int i=0;i<hz;i++){
                double start=coast.position;
                if(walletStep(&coast,1./hz))break;
                VERIFY_MOTION(fabs(coast.position-start)<=8./hz+.0001);
                VERIFY_MOTION(dir*(coast.position-5)>=0&&dir*(coast.position-5)<3.04);
            }
            VERIFY_MOTION(coast.position==coast.goal&&coast.rate==0);
        }
        for(int speed=-8;speed<=8;speed++){
            RZDeckMotion m={4.3,speed,round(4.3+speed*.14)};
            double t=0;
            while(!walletStep(&m,1./hz)){
                t+=1./hz;
                VERIFY_MOTION(t<1.4&&fabs(m.rate)<=8);
                VERIFY_MOTION(m.position>=lo(4.3,m.goal)-.23&&m.position<=hi(4.3,m.goal)+.23);
            }
            VERIFY_MOTION(m.position==m.goal&&m.rate==0);
        }
        double pitch=0,rate=0,priorDistance=0,priorOpacity=1;
        int finishes=0;
        for(int step=0;step<hz;step++){
            double t=(double)step/hz-.08;
            RZWalletExit up=walletExitAt(t,1),down=walletExitAt(t,0);
            VERIFY_MOTION(up.progress==down.progress&&up.pitch==-down.pitch);
            VERIFY_MOTION(up.alpha<=priorOpacity&&up.progress>=priorDistance&&up.scale>.8);
            if(up.progress>=1&&priorDistance<1)finishes++;
            priorDistance=up.progress;priorOpacity=up.alpha;
            walletAngle(&pitch,&rate,step<hz/3?.14:0,1./hz);
            VERIFY_MOTION(fabs(pitch)<.17);
            CATransform3D m=walletRotation(245,1.018,pitch,-.1,.045);
            // Both tangent axes have the same length and stay perpendicular.
            VERIFY_MOTION(fabs(m.m11*m.m21+m.m12*m.m22+m.m13*m.m23)<1e-8);
            VERIFY_MOTION(fabs(m.m11*m.m11+m.m12*m.m12+m.m13*m.m13-1.018*1.018)<1e-8);
            VERIFY_MOTION(fabs(m.m21*m.m21+m.m22*m.m22+m.m23*m.m23-1.018*1.018)<1e-8);
        }
        VERIFY_MOTION(fabs(pitch)<.001&&finishes==1&&priorOpacity==0);
    }
    CGPoint target={195,43};
    VERIFY_MOTION(walletInDrop((CGPoint){201,46},target,240)&&!walletInDrop((CGPoint){195,112},target,240));
    VERIFY_MOTION(walletDropAction(1,1,1,1)==RZWalletAskDelete);
    VERIFY_MOTION(walletDropAction(0,1,1,1)==RZWalletCancel);
    VERIFY_MOTION(walletDropAction(1,0,1,1)==RZWalletCancel);
    VERIFY_MOTION(walletDropAction(1,0,0,0)==RZWalletCancel);
    VERIFY_MOTION(walletDropAction(1,0,0,1)==RZWalletSort);
    VERIFY_MOTION(backIntent((CGPoint){-640,120},0,0)&&backIntent((CGPoint){640,120},1,1));
    VERIFY_MOTION(!backIntent((CGPoint){-640,120},1,0)&&!backIntent((CGPoint){100,600},0,0));
    VERIFY_MOTION(backComplete(110,100,390)&&!backComplete(24,50,390)&&backComplete(39,870,390));
    puts("PASS: landscape passes, constant aspect ratio and depth at three grips, two directions, fling, sorting and removal. 7 phones, 0-35 accounts.");
}
static void checkSheetMotion(void){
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
    puts("PASS: header alignment, continuous sheet dimming and reverse travel, both horizontal directions, down drag and reduced motion.");
}
static void checkHomeUnderlay(void){
    const double phones[][3]={{320,568,20},{375,667,20},{375,812,44},{390,844,47},
                              {402,874,62},{430,932,59},{440,956,62}};
    for(int i=0;i<7;i++){
        double width=phones[i][0],height=phones[i][1],top=phones[i][2];
        double reel=lo(256,hi(184,lo(width*.61,height*.295)));
        double y=top+RZPageTop+reel+47;
        for(double bottom=0;bottom<=110;bottom+=.5){
            RZHomeList area=homeListLayout(height,y,bottom);
            VERIFY_MOTION(area.y==y+1&&fabs(area.height-hi(110,height-y-hi(bottom,80)))<1e-6);
            VERIFY_MOTION(area.underlayY>=area.y&&area.underlayY<height);
            VERIFY_MOTION(area.y+area.height>=area.underlayY+.999);
            VERIFY_MOTION(height-area.underlayY>=bottom);
        }
    }
    // A 440 pt screen with an 83 pt bottom inset exposed 82 pt of page tint.
    RZHomeList large=homeListLayout(956,62+RZPageTop+256+47,83);
    VERIFY_MOTION(large.y+large.height==956-82&&large.underlayY==956-83);
    puts("PASS: continuous list background under floating tabs, unchanged day/calendar frames, 7 sizes and 221 bottom insets.");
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
    const double screens[][4]={{320,568,20,49},{375,667,20,49},{375,812,44,83},
                                {393,852,59,94},{402,874,62,94},{430,932,59,95},{440,956,62,94}};
    for(int i=0;i<7;i++){
        double w=screens[i][0],h=screens[i][1],top=screens[i][2],bottom=screens[i][3];
        RZViewport full=rzViewport(h,top,0),page=rzViewport(h,top,1);
        VERIFY_MOTION(full.y==0&&full.top==top&&full.height==h);
        VERIFY_MOTION(page.y==top&&page.top==0&&page.y+page.height==h);
        double start=RZReportHeading+RZReportTools+lo(300,w*.71)+11+88;
        RZMonthTools controls=monthTools(w);
        VERIFY_MOTION(controls.next==controls.margin+2*RZAction);
        VERIFY_MOTION(controls.chartX>=controls.next+RZAction+8);
        VERIFY_MOTION(controls.chartX+controls.chartWidth==w-RZPageInset);
        for(int n=0;n<=24;n++){
            double end=start+RZSectionHeight+n*68,limit=hi(0,end+bottom+16-page.height);
            VERIFY_MOTION(page.y+end-limit<=h-bottom-16+.001);
            double focus=lo(limit,reportDetailsOffset(start));
            VERIFY_MOTION(start-reportToolsY(focus)>=RZReportTools+5.99);
            // Month tools stay below the common title, even in overscroll.
            for(double y=-80;y<=limit+80;y+=.25){
                double screenY=page.y+reportToolsY(y)-y;
                VERIFY_MOTION(fabs(screenY-(top+RZPageTop))<.0001);
            }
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
    puts("PASS: safe scrolling, pinned month, reachable rows, wallet coordinates and pan directions.");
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
        RZChartPose empty=rzChartPose(.001*j,1);
        VERIFY_MOTION(hi(empty.dial,empty.guides)>.1);
        double rise=rzColumnRise(.001*j,0,1,(RZRibbon){0},0,0);
        VERIFY_MOTION(rise>=0&&rise<=1);
        if(!j||j==1000)VERIFY_MOTION(rise==(j==1000));
    }
    puts("PASS: chart round trips and interruptions at 60/90/120 Hz, empty months.");
}
static void checkChartGeometry(double width){
    double w=width-40,h=lo(300,width*.71),bw=lo(34,w*.09),scale=h/280;
    for(int c=0;c<6;c++)for(int tall=0;tall<2;tall++){
        double x=w*(c+.5)/6,bh=tall?h-104:6,y=h-40-bh*.5,previous[6]={0};
        for(int j=0;j<=1000;j++){
            double t=.001*j;
            RZChartPose pose=rzChartPose(t,0);
            RZRibbon s=rzProject(w,h,x,y,bw,bh,pose.unroll);
            double lift=6.8*scale*(1-pose.unroll),depth=2.4*scale*(1-pose.unroll);
            VERIFY_MOTION(s.length>s.bend*(s.edge+.18*lift));
            VERIFY_MOTION(!pose.labels||pose.unroll==1);
            for(int col=0;col<6;col++){
                double cx=w*(col+.5)/6;
                double rise=rzColumnRise(t,col-c,0,s,cx,bw);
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
                if(j==1000)VERIFY_MOTION(fabs(a.x-(x-side*bw*.5))<.001&&fabs(a.y-(h-40-bh*i/60.))<.001);
            }
        }
    }
}
int main(void){
    checkCelebration();
    checkSheetMotion();
    checkFoldedWallet();
    checkHomeUnderlay();
    checkTimelineSelection();
    checkReportScrolling();checkChartTiming();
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
            RZWalletGrid g=walletGrid(width,top+RZPageTop+128+savingsSpace(height-top,bottom,(width-38)/1.605));
            VERIFY_MOTION(g.h>=84 && g.w>130);
            VERIFY_MOTION(fabs(g.w/g.h-1.605)<.00001);
            VERIFY_MOTION(fabs(walletSlot(g,0).x-g.w*.5-19)<.001);
            VERIFY_MOTION(fabs(walletSlot(g,1).x+g.w*.5-width+19)<.001);
            double end=walletSlot(g,n-1).y+g.h*.5;
            double offset=hi(0,end+bottom+18-height);
            VERIFY_MOTION(end-offset<=height-bottom-16.99);
            for(int i=0;i<n;i++)for(int j=0;j<n;j++){
                CGPoint a=walletSlot(g,i),b=walletSlot(g,j);
                VERIFY_MOTION(a.x-g.w*.5>=18&&a.x+g.w*.5<width-18);
                VERIFY_MOTION(i==j||fabs(a.x-b.x)>=g.w+g.gap-.00001||fabs(a.y-b.y)>=g.h+g.gap-.00001);
                VERIFY_MOTION(walletDestination(g,n,i,b)==j);
                long used[31]={0};
                for(int k=0;k<n;k++){
                    long v=walletNeighbor(k,i,j);VERIFY_MOTION(v>=0&&v<n);VERIFY_MOTION(!used[v]++);
                }
            }
        }
        checkChartGeometry(width);
    }
    for(int n=1;n<300;n++)for(int v=-5000;v<5000;v+=43){
        double step=102.45,now=step*(n-1)*.4;
        double y=reelTarget(now,now+v,step,n);
        VERIFY_MOTION(y>=0&&y<=(n-1)*step&&fabs(round(y/step)-y/step)<1e-6);
        VERIFY_MOTION(reelTarget(0,-1000,step,n)==0);
        VERIFY_MOTION(reelTarget((n-1)*step,100000,step,n)==(n-1)*step);
        VERIFY_MOTION(fabs(reelEdge(v))<12);
    }
    puts("PASS: 6 phone sizes, 2-31 cards, every reorder, 72,072 graph frames, finite reel and edge damping.");
}
