#pragma once
#include "DesignTokens.h"
#include "MotionSpec.h"
typedef struct {double x,y,w,h,gap;} RZWalletGrid;
// Reserve a compact summary and toolbar first. Any remaining space belongs
// to the real cards, including on phones with a floating tab bar.
typedef struct {double summary,divider,actions,first;} RZWalletOverview;
static RZWalletOverview walletOverview(double start,double height,double bottom){
    double available=height-bottom-start-16;
    double summary=hi(140,lo(204,available*.285));
    double row=hi(56,lo(78,available*.105));
    return (RZWalletOverview){summary,round(summary*.485),summary+(row-44)*.5,start+summary+row};
}
typedef struct {double pad,center,stashX,stashW,netY,netH;} RZNetHeader;
static RZNetHeader walletNetHeader(double width,RZWalletOverview layout,double textWidth){
    int compact=layout.summary<166;
    double pad=compact?RZSpaceM:RZInset,center=compact?19:24;
    double span=lo(width-2*pad-92,hi(78,textWidth+43));
    double netY=center+15;
    return (RZNetHeader){pad,center,width-pad-span,span,netY,layout.divider-netY-2};
}
// Match the savings row margins. More accounts add rows, never shrink cards.
static RZWalletGrid walletGrid(double width,double first){
    double gap=width>=390?RZSpaceM:10,w=(width-2*RZInset-gap)*.5;
    return (RZWalletGrid){RZInset,first,w,w/1.605,gap};
}
static CGPoint walletSlot(RZWalletGrid g,long index){
    return (CGPoint){g.x+g.w*.5+(index%2)*(g.w+g.gap),g.y+g.h*.5+(index/2)*(g.h+g.gap)};
}
// Reveal the whole selected row with the smallest scroll. Keep the summary
// pinned whenever at least one row fits below the account toolbar.
static double walletGridOffset(RZWalletGrid g,long index,double height,double bottom){
    return hi(0,walletSlot(g,index).y+g.h*.5+bottom+16-height);
}
static int walletPinsHeader(RZWalletGrid g,double height,double bottom){
    return height-bottom-16-g.y>=g.h;
}
static double walletHeaderOffset(RZWalletGrid g,double offset,double height,double bottom){
    return walletPinsHeader(g,height,bottom)?offset:0;
}
static long walletDestination(RZWalletGrid g,long count,long old,CGPoint center){
    CGPoint first=walletSlot(g,0);
    double x=(center.x-first.x)/(g.w+g.gap),y=(center.y-first.y)/(g.h+g.gap);
    long col=fabs(x-old%2)<.56?old%2:(x>.5);
    long row=fabs(y-old/2)<.56?old/2:(long)round(y);
    row=(long)lo((count-1)/2,hi(0,row));
    return (long)lo(count-1,row*2+col);
}
static long walletNeighbor(long index,long from,long to){
    if(index==from)return to;
    return index+(index>=to&&index<from?1:index<=to&&index>from?-1:0);
}

static double walletClamp(double x){return lo(1,hi(0,x));}
static double walletEase(double x){x=walletClamp(x);return x*x*(3-2*x);}
// Orthogonal axes for a rigid card rotated about X, Y and Z. Perspective
// is applied once to the whole surface, including its art and shadow.
static CATransform3D walletRotation(double h,double scale,double pitch,double yaw,double roll){
    double a=cos(pitch),b=sin(pitch),c=cos(yaw),d=sin(yaw),e=cos(roll),f=sin(roll);
    double z=-scale/(4.6*h);
    return (CATransform3D){
        scale*c*e,scale*c*f,-scale*d,-z*d,
        scale*(b*d*e-a*f),scale*(b*d*f+a*e),scale*b*c,z*b*c,
        scale*(a*d*e+b*f),scale*(a*d*f-b*e),scale*a*c,z*a*c,
        0,0,0,1
    };
}
// The near edge of a tilted neighbour must never poke through the card
// in front. Keep its homogeneous perspective division, but composite the
// projected face at constant Z. Painter order is the only depth order.
static CATransform3D walletMatrix(double h,double scale,double pitch,double yaw,double roll){
    CATransform3D m=walletRotation(h,scale,pitch,yaw,roll);
    m.m13=m.m23=m.m31=m.m32=m.m34=0;
    m.m33=1;
    return m;
}
static CGPoint walletProject(CATransform3D m,CGPoint p){
    double w=1+p.x*m.m14+p.y*m.m24;
    return (CGPoint){(p.x*m.m11+p.y*m.m21)/w,(p.x*m.m12+p.y*m.m22)/w};
}
// Full-width staggered horizontal stack. No space for a second account strip.
typedef struct {
    long count,peers;
    double top,card,span,band,stride,end,width;
    double tilt,heading,logo;
} RZWalletStack;
typedef struct {double grip;} RZWalletPull;
typedef struct {double dx,center,scale,pitch,yaw,roll,alpha,depth,face,lift;} RZStackPose;
static RZWalletStack walletStack(double top,double h,double height,double bottom,long count){
    double width=h*1.605+2*RZInset,end=height-bottom-16,room=hi(0,end-top);
    double minH=width*.74/1.605;
    // Keep the original front card size. Use the spare space above and
    // below the deck for the additional named row before tightening gaps.
    long peers=count<=1?0:count>2&&room-minH>=129?2:1;
    double span=peers?lo(width*.858,hi(width*.74,(room-20-55*peers)*1.605)):width-2*RZInset;
    double cardHeight=span/1.605;
    double band=peers?hi(42,lo(width*.166,(room-cardHeight-20)/peers)):0;
    double inset=hi(9,lo(peers==2?24:42,(room-cardHeight-peers*band)*.32));
    double tilt=1,heading=30,logo=32;
    double scale=span/(width-2*RZInset);
    double minimum=.043*cardHeight*.5+23*scale;
    if(count>=4&&room-cardHeight>=3*minimum+4){
        peers=3;
        double extra=room-cardHeight;
        band=hi(minimum,lo(58,extra*.29));
        inset=lo(22,(extra-3*band)*.42);
        tilt=walletClamp((band-27)/37);
        double available=(band-.043*cardHeight*.5)/scale;
        heading=lo(26,hi(11.5,available*.49));
        logo=lo(32,hi(18,available*.68));
    }
    return (RZWalletStack){count,peers,top+inset,h,span,band,hi(135,span*.78),end,width,tilt,heading,logo};
}
static double walletEdge(RZWalletStack s,double p){
    return s.count>=3?0:(hi(0,lo(s.count-1,p))-p)*s.stride;
}
static long walletWrap(long i,long n){return n>0?(i%n+n)%n:0;}
// Keep the gesture origin unwrapped until landing. Grabbing a moving
// stack at N - .2 is a grab on N, even though its displayed index is 0.
static long walletAnchor(double position){return (long)floor(position+.5);}
// Slots behind the front are consecutive. Advancing the cursor by one
// moves each retained card up exactly one row, even across the wrap.
static long walletSeat(RZWalletStack s,long front,long depth){
    return walletWrap(front-depth,s.count);
}
static int walletNearDeck(RZWalletStack s,long index,long front){
    long behind=walletWrap(front-index,s.count);
    return behind<=s.peers+2||behind>=s.count-2;
}
static long walletRank(RZWalletStack s,long index,long focus){
    return walletWrap(focus-index,s.count);
}
static double walletRestRoll(RZWalletStack s,long rank){
    return s.tilt*(rank==1?.045:rank==2?-.047:rank==3?.017:0);
}
// During a drag the two adjacent resting stacks cover at most five
// distinct slots. Include the previous window to hide departed views
// even after a dropped frame or a jump across the wrap-around.
enum { RZDealWindow=5, RZDealLimit=2*RZDealWindow };
static int walletDealIndices(RZWalletStack s,double before,double after,long *slots){
    long a=(long)floor(before)-s.peers,b=(long)floor(after)-s.peers;
    int n=0;
    for(int window=0;window<(a==b?1:2);window++){
        long first=window?b:a;
        for(int k=0;k<s.peers+2&&n<s.count;k++){
            long i=walletWrap(first+k,s.count);int j=0;
            while(j<n&&slots[j]!=i)j++;
            if(j==n)slots[n++]=i;
        }
    }
    return n;
}
static RZStackPose walletDrawnPose(RZWalletStack s,long index,double position,int motion,RZWalletPull pull){
    if(s.count<=1)return (RZStackPose){0,s.top+s.card*.5,1,0,0,0,1,0,1,0};
    if(!motion)position=walletAnchor(position);
    double p=s.count>=3?position:hi(0,lo(s.count-1,position));
    double t=p-floor(p),blend=walletEase(t);
    long a=walletWrap((long)floor(p),s.count),b=walletWrap(a+1,s.count);
    long rankA=walletRank(s,index,a),rankB=walletRank(s,index,b);
    double from=lo(s.peers,rankA),to=lo(s.peers,rankB);
    double depth=from+(to-from)*blend;
    // Shared rows never disappear. On longer decks retire just the last
    // row before the incoming face clears the edge of the stack.
    double visible=1;
    if(rankA>s.peers)visible=rankB<=s.peers?walletEase((t-.24)/.20):0;
    else if(rankB>s.peers)visible=1-walletEase((t-.03)/.21);
    double angleA=walletRestRoll(s,rankA),angleB=walletRestRoll(s,rankB);
    double theta=motion?angleA+(angleB-angleA)*blend:0;
    double base=s.top+s.peers*s.band+s.span/3.21;
    double dx=s.span*.54*sin(theta),y=base-depth*s.band;
    double scale=s.span/(1.605*s.card)*(1-.043*depth);
    double face=1-walletEase(depth/.72),lift=0;
    if((index==a||index==b)&&t>0){
        double arc=sin(3.141592653589793*t);
        lift=arc*(.5+.5*arc);
        double side=index==a?-1:1;
        dx+=(side*s.span*.552-dx)*lift;
        // The old front follows its row along the entire arc, without a
        // second lift. Only the card coming around the side needs clearance.
        if(index==b)y+=(base-y-9)*lift;
        theta+=(side*.095-.023*hi(-1,lo(1,pull.grip))-theta)*lift;
        face=hi(face,walletEase((lift-.08)/.6));
    }
    return (RZStackPose){dx+walletEdge(s,position),y,scale,0,0,theta,visible,depth,face,lift};
}
static RZStackPose walletPose(RZWalletStack s,long index,double position,int motion){
    return walletDrawnPose(s,index,position,motion,(RZWalletPull){0});
}
// Before changing z-order, clear the highest corner of every nearer card.
// The moving pass stays opaque. Only the cards in front hide it as it slides in.
static RZStackPose walletFoldClearance(RZWalletStack s,long front,long depth,double releaseY){
    RZStackPose p=walletPose(s,walletSeat(s,front,depth),front,1);
    double y=releaseY;
    for(long d=0;d<depth;d++){
        RZStackPose q=walletPose(s,walletSeat(s,front,d),front,1);
        double edge=q.center-.5*s.card*q.scale*(cos(q.roll)+1.605*fabs(sin(q.roll)));
        y=lo(y,edge-.5*s.card*p.scale-6);
    }
    p.center=y;p.roll=0;p.lift=.5;p.face=1;
    return p;
}
static double walletDrag(RZWalletStack s,double start,double delta){
    if(s.count<2)return 0;
    if(s.count>=3){
        long origin=walletAnchor(start);
        return hi(origin-1,lo(origin+1,start-delta/s.stride));
    }
    double origin=start*s.stride,end=(s.count-1)*s.stride,raw=origin-delta;
    double excess=origin-hi(0,lo(end,origin));
    if(excess){
        if(delta*excess>=0&&fabs(delta)<=fabs(excess))return raw/s.stride;
        if(delta*excess<0)raw+=excess*fabs(excess)/hi(.001,14-fabs(excess));
    }
    double edge=hi(0,lo(end,raw)),extra=raw-edge;
    return (edge+extra*14/(14+fabs(extra)))/s.stride;
}

static long walletStop(RZWalletStack s,double position,double speed,long start){
    if(s.count<2)return 0;
    // Velocity can complete a short flick or cancel a reversal. It must
    // never choose a second card or launch in the opposite direction.
    int direction=position<start?-1:1;
    double distance=fabs(position-start)*s.stride,threshold=lo(38,s.width*.09);
    double assist=hi(-.35*s.stride,lo(threshold,direction*speed*.11));
    long next=distance>=7&&distance+assist>=threshold?start+direction:start;
    return s.count==2?(long)hi(0,lo(1,next)):next;
}
// Resolve a caught glide from the rendered position. If the finger only
// nudges it, keep the old destination. Moving back toward the nearest seat
// must not launch the card on the far side of that seat.
static long walletLanding(RZWalletStack s,double grip,double position,double speed,long pending){
    long seat=walletAnchor(grip);
    if(fabs(grip-seat)>.001){
        double distance=position-grip;
        if(fabs(distance)*s.stride<7)return pending;
        if((position-seat)*distance<=0)return seat;
    }
    return walletStop(s,position,speed,seat);
}
static const double walletDecay=5.6;
typedef struct {double from,to,began,duration,slope;} RZWalletGlide;
static RZWalletGlide walletGlide(double from,long to,double speed,double stride,double now){
    double span=to-from,distance=fabs(span);
    double along=span*speed>0?fabs(speed)/hi(1,stride):0;
    double time=MotionSpec.tap+(MotionSpec.expand-MotionSpec.tap)*lo(1,distance);
    // Normalize the critically damped response at a finite endpoint. Clamp
    // velocity to guarantee a monotone landing even after a very fast flick.
    double slope=lo(walletDecay,along*time/hi(.001,distance));
    return (RZWalletGlide){from,to,now,time,slope};
}
static double walletGlideAt(RZWalletGlide g,double now){
    double t=(now-g.began)/g.duration;
    if(t<=0)return g.from;
    if(t>=1)return g.to;
    double decay=walletDecay;
    double end=1-(1+decay-g.slope)*exp(-decay);
    double f=1-(1+(decay-g.slope)*t)*exp(-decay*t);
    return g.from+(g.to-g.from)*walletClamp(f/end);
}
// Use the upcoming display time. Limit the lead to the last 10 ms and
// one percent of a seat, even on a short or interrupted glide.
static int walletLandingFrame(RZWalletGlide g,double targetTime,double position){
    return g.began+g.duration-targetTime<=.010&&fabs(g.to-position)<=.01;
}
static RZStackPose walletMiniPose(RZWalletGrid g,long index,double width){
    CGPoint slot=walletSlot(g,index);
    return (RZStackPose){slot.x-width*.5,slot.y,g.w/(width-2*RZInset),0,0,0,1,0,0,0};
}
static double walletRange(double x,double a,double b){return walletEase((x-a)/(b-a));}
static double walletMix(double a,double b,double t){return a+(b-a)*t;}
// One physical timeline for both layouts. The host supplies the measured
// left preview and the final seat in wallet coordinates.
static const double walletInsertSeconds=1.24,walletContactSeconds=1.24*.916;
static const double walletInsertEnd=1.24*.916+.410;
static RZStackPose walletArrival(RZStackPose source,RZStackPose target,double peak,double middle,double time,int grid){
    if(time>=walletInsertSeconds)return target;
    double t=walletClamp(time/walletInsertSeconds),tau=6.283185307179586;
    double grow=walletRange(t,0,.49),land=walletRange(t,.535,.92);
    double air=1-walletRange(t,.68,.92),beat=sin(tau*.5*walletRange(t,.916,1));
    RZStackPose p=target;
    p.dx=source.dx*(1-grow)+target.dx*land;
    p.center=source.center+(middle-source.center)*grow+(target.center-middle)*land
        -8*sin(tau*.5*t)*air+beat*(grid?4:1.45);
    p.scale=(source.scale+(peak-source.scale)*grow+(target.scale-peak)*land)*(1-beat*(grid?.019:.0015));
    p.pitch=-.085*sin(tau*t)*air;
    p.yaw=tau*walletRange(t,.125,.86);
    p.face=grid&&t>=.5?0:1;p.lift=sin(tau*.5*t)*air;
    return p;
}
static RZStackPose walletPressed(RZStackPose p,double seconds){
    double u=walletClamp((seconds-.015*p.depth)/.335),q=u*8.7;
    double y=2.6*exp(-.44*p.depth)*q*exp(1-q)*(1-walletRange(u,.76,1));
    p.center+=y;p.scale-=y*.0009;
    return p;
}
// Sample the impulse over the area of a real card. In-plane and angular
// motion depend on the direction to the new card, not an ordinal delay.
static RZStackPose walletGridImpact(RZStackPose p,RZWalletGrid g,double seconds){
    if(seconds<0||seconds>=.405)return p;
    double sx=p.dx-(g.x+g.w*.5-(g.w*2+g.gap+2*RZInset)*.5),sy=p.center-(g.y+g.h*.5);
    double col=sx/(g.w+g.gap),row=sy/(g.h+g.gap);
    double t=seconds-lo(.064,hi(0,(__builtin_sqrt(col*col+row*row)-1)*.030))+.008;
    if(t<=0||t>=.34)return p;
    double w=g.w,h=g.h,span=2*w+g.gap;
    double nearX=sx==0?w/12:sx-w*5./12,nearY=sy==0?h/8:sy-h*3./8;
    double first=__builtin_sqrt(nearX*nearX+nearY*nearY);
    double x=0,y=0,z=0,pitch=0,yaw=0,roll=0;
    for(int j=0;j<4;j++)for(int k=0;k<6;k++){
        double rx=((k+.5)/6-.5)*w,ry=((j+.5)/4-.5)*h;
        double dx=sx+rx,dy=sy+ry,d=__builtin_sqrt(dx*dx+dy*dy);
        double dt=t-(d-first)/hi(3650,13*span);
        if(dt<=0||d<=0)continue;
        double damp=exp(-d/(span*1.23)-16.8*dt)*(1-walletRange(t,.214,.339))/24;
        double lateral=damp*735*sin(34*dt)/34,pressure=damp*1810;
        x+=dx/d*lateral;y+=dy/d*lateral;
        z+=pressure*sin(38*dt)/38;
        pitch+=12*ry*pressure*sin(41*dt)/(41*h*h);
        yaw-=12*rx*pressure*sin(35*dt)/(35*w*w);
        roll+=12*(rx*dy-ry*dx)/d*lateral/(w*w+h*h);
    }
    p.dx+=x;p.center+=y;p.scale*=660/(660-hi(-24,lo(24,z)));
    p.pitch=hi(-.24,lo(.24,pitch));p.yaw=hi(-.24,lo(.24,yaw));p.roll=hi(-.069,lo(.069,roll));
    return p;
}
static int walletDetailPan(CGPoint v,double offset,int duringTurn){
    if(duringTurn)return fabs(v.y)>fabs(v.x);
    return v.y>fabs(v.x)&&offset<=.5;
}
// Closed-form critically damped step. A missed display tick consumes the
// entire elapsed time; the cost per tick is independent of the frame gap.
static void walletDamp(double *x,double *rate,double target,double dt,double omega){
    if(dt<=0)return;
    if(dt>.6){*x=target;*rate=0;return;}
    double offset=*x-target,v=*rate+omega*offset,f=exp(-omega*dt);
    *x=target+(offset+v*dt)*f;
    *rate=(*rate-omega*v*dt)*f;
}
static void walletAngle(double *angle,double *rate,double target,double dt){
    walletDamp(angle,rate,target,dt,20);
}
static RZStackPose walletBlend(RZStackPose a,RZStackPose b,double t){
    return (RZStackPose){
      walletMix(a.dx,b.dx,t),walletMix(a.center,b.center,t),walletMix(a.scale,b.scale,t),
      walletMix(a.pitch,b.pitch,t),walletMix(a.yaw,b.yaw,t),walletMix(a.roll,b.roll,t),
      walletMix(a.alpha,b.alpha,t),t<.5?a.depth:b.depth,walletMix(a.face,b.face,t),walletMix(a.lift,b.lift,t)};
}
static const double walletOpenSeconds=.72, walletCloseSeconds=.59;
static double walletElapsed(double start,double target,double duration){
    return walletClamp((target-start)/duration);
}
// A single, interruptible journey between the real touched pass and the
// account's detail header. Rotation is about its vertical axis, never a fold.
typedef struct { RZStackPose pose;double reveal,shade,retreat;int back,raised; } RZWalletTurn;
static RZWalletTurn walletTurnAt(RZStackPose source,double destination,double t,int motion){
    t=walletClamp(t);
    double lift=walletRange(t,.058,.955),spin=motion?walletRange(t,.125,.86):0;
    double direction=source.dx<0?-1:1;
    double arc=sin(3.141592653589793*t);
    RZStackPose p=walletBlend(source,(RZStackPose){0,destination,1,0,0,0,1,0,1,0},lift);
    p.dx=source.dx*(1-walletRange(t,.055,.91));
    p.scale=walletMix(source.scale,1,walletRange(t,.13,.946));
    if(motion){
        p.center-=arc*8+sin(3.141592653589793*walletRange(t,0,.52))*14;
        p.scale*=1-.014*sin(3.141592653589793*walletClamp(t/.135))+.025*arc;
        p.roll=source.roll*(1-walletRange(t,.05,.68));
        p.pitch-=.085*sin(6.283185307179586*t);
        p.yaw+=direction*6.283185307179586*spin;
        p.lift+=arc;
    }
    p.depth=source.depth;p.face=walletMix(source.face,1,walletRange(t,.34,.46));
    p.alpha=walletMix(source.alpha,1,walletRange(t,0,.13));
    return (RZWalletTurn){p,walletRange(t,.52,1),motion?.20*arc:0,1-(motion?.065:0)*lift,
        cos(p.yaw)<0,spin>=.25};
}
static double walletTurnDrag(double initial,double delta,double distance){
    return walletClamp(initial-delta/hi(1,distance));
}
static int walletTurnClose(double progress,double speed){
    if(speed< -390)return 0;
    return progress<.68||(progress<.95&&speed>560);
}
// The grip, rather than the centre of a tall pass, chooses the slot.
// Repeated small reversals stay in the same slot until the threshold.
static long walletSortIndex(RZWalletStack s,double row,long old){
    if(s.count<2)return 0;
    if(fabs(row-old)<.58)return old;
    return (long)hi(0,lo(s.count-1,round(row)));
}
// Reorder relative to the visible front. In a circular stack the next
// depth can be the last array element, even when the front index is zero.
static long walletFoldSlot(RZWalletStack s,long front,long index,long fromDepth,long toDepth){
    return walletSeat(s,front,walletNeighbor(walletRank(s,index,front),fromDepth,toDepth));
}
static long walletFoldTarget(RZWalletStack s,long origin,long current,double dx,double dy,double shift){
    double delta=fabs(dy)>=fabs(dx)?-dy:dx;
    return walletSortIndex(s,origin+shift+delta/hi(1,s.band),current);
}
static long walletFoldFocus(RZWalletStack s,long front,long destination){
    return walletSeat(s,front,(long)hi(0,destination-s.peers));
}
// Visible part of a rear pass, measured in its own unrotated coordinates.
// The line follows the top edge of the card immediately in front.
static double walletFoldBoundary(RZWalletStack s,long depth,double x){
    if(depth<=0||depth>s.peers)return s.card;
    RZStackPose p=walletPose(s,walletSeat(s,0,depth),0,1);
    RZStackPose q=walletPose(s,walletSeat(s,0,depth-1),0,1);
    double nx=-sin(q.roll),ny=cos(q.roll),a=p.roll-q.roll;
    double y=(-s.card*q.scale*.5-nx*(p.dx-q.dx)-ny*(p.center-q.center))/p.scale;
    return s.card*.5+(y-x*sin(a))/cos(a);
}
static const double walletDropRadius=32;
// Support of the rounded lower edge in the tilted card's projected plane.
static double walletLowerEdge(CATransform3D m,double h){
    double edge=0;
    for(int i=-6;i<=6;i++){
        double a=i*.2617993877991494;
        CGPoint p={(i<0?-1:1)*(h*1.605*.5-22)+22*sin(a),h*.5-22+22*cos(a)};
        edge=hi(edge,walletProject(m,p).y);
    }
    return hi(edge,walletProject(m,(CGPoint){22-h*1.605*.5,h*.5}).y);
}
static double walletPointDistance2(CGPoint a,CGPoint b,CGPoint p){
    double x=p.x-a.x,y=p.y-a.y,dx=b.x-a.x,dy=b.y-a.y;
    double t=walletClamp((x*dx+y*dy)/hi(.000001,dx*dx+dy*dy));
    x-=t*dx;y-=t*dy;return x*x+y*y;
}
// The button is a horizontal line swept by a circle. Compare that line
// to the card's projected rounded perimeter, in viewport coordinates.
// Quarter-point tolerance covers the chord error on a 22pt corner.
static int walletTouchesDrop(CATransform3D m,CGPoint card,double h,CGPoint button,double width){
    double r=walletDropRadius,s=hi(0,width*.5-r),limit=(r+.25)*(r+.25);
    CGPoint a={-s,0},b={s,0},previous={0},first={0};
    static const double arc[]={1,.9659258263,.8660254038,.7071067812,.5,.2588190451,0};
    double x=h*1.605*.5-22,y=h*.5-22;
    int positive=0,negative=0;
    for(int i=0;i<=28;i++){
        CGPoint p=first;
        if(i<28){
            int k=i%7;
            double u=22*arc[k],v=22*arc[6-k];
            CGPoint corner;
            switch(i/7){
                case 0:corner=(CGPoint){x+u,y+v};break;
                case 1:corner=(CGPoint){-x-v,y+u};break;
                case 2:corner=(CGPoint){-x-u,-y-v};break;
                default:corner=(CGPoint){x+v,-y-u};break;
            }
            p=walletProject(m,corner);p.x+=card.x-button.x;p.y+=card.y-button.y;
        }
        if(!i){previous=first=p;continue;}
        double side=previous.x*p.y-p.x*previous.y;
        positive|=side>0;negative|=side<0;
        if((p.y>0)!=(previous.y>0)&&fabs(side/(p.y-previous.y))<=s)return 1;
        if(walletPointDistance2(a,b,p)<=limit||walletPointDistance2(previous,p,a)<=limit||
           walletPointDistance2(previous,p,b)<=limit)return 1;
        previous=p;
    }
    return !positive||!negative;
}
enum { RZWalletCancel, RZWalletSort, RZWalletRemove };
static int walletDropAction(int ended,int inside,int visited,int inList){
    if(!ended)return RZWalletCancel;
    if(inside)return RZWalletRemove;
    return !visited&&inList?RZWalletSort:RZWalletCancel;
}
#include "WalletBreak.h"
