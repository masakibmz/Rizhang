#pragma once
typedef struct {double x,y,w,h,gap;} RZWalletGrid;
static double savingsSpace(double height,double bottom,double card){
    return hi(46,lo(60,height-bottom-194-card-50-14));
}
// Match the savings row margins. More accounts add rows, never shrink cards.
static RZWalletGrid walletGrid(double width,double first){
    double gap=width>=390?12:10,w=(width-38-gap)*.5;
    return (RZWalletGrid){19,first,w,w/1.605,gap};
}
static CGPoint walletSlot(RZWalletGrid g,long index){
    return (CGPoint){g.x+g.w*.5+(index%2)*(g.w+g.gap),g.y+g.h*.5+(index/2)*(g.h+g.gap)};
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
// Three visible rigid cards. The inactive cards tuck in behind the selected
// account and expose their outer corners. The full grid still uses every card.
typedef struct {
    long count,peers;
    double top,card,span,band,stride,end,width,rise;
} RZWalletStack;
typedef struct {
    double dx,center,scale,pitch,yaw,roll,alpha,side,face,lift;
} RZStackPose;
static RZWalletStack walletStack(double top,double h,double height,double bottom,long count){
    double w=h*1.605+38,end=height-bottom-16,room=hi(0,end-top);
    long peers=(long)hi(0,lo(2,count-1));
    double span=peers?lo(w*.775,hi(w*.56,(room-25)/.94)):lo(w*.84,hi(.60*w,(room-18)*1.605));
    double rise=peers?span*.295:0;
    double inset=hi(8,(room-span/1.605-rise)*.40);
    return (RZWalletStack){count,peers,top+inset,h,span,peers?w*.152:0,span*.78,end,w,rise};
}
static long walletWrap(long index,long n){
    return n>0?(index%n+n)%n:0;
}
static long walletSide(RZWalletStack s,long index,long focus){
    if(index==focus)return 0;
    if(s.count==2)return index<focus?-1:1;
    if(index==walletWrap(focus-1,s.count))return -1;
    if(index==walletWrap(focus+1,s.count))return 1;
    return 2;
}
static double walletPeekWidth(double width){return width*.42;}
static double walletPeekCenter(double width,int side){return width*(side<0?.233:.767);}
static RZStackPose walletPose(RZWalletStack s,long index,long focus,int motion){
    long side=walletSide(s,index,focus);
    double scale=s.span/(1.605*s.card),base=s.top+s.rise+s.span/3.21;
    if(!side)return (RZStackPose){0,base,scale,0,0,0,1,0,1,0};
    if(side==2)return (RZStackPose){0,base-.65*s.rise,scale*.78,0,0,0,0,0,0,0};
    double angle=side<0?-.158:.132;
    double reach=lo(.17*s.width,(s.width-s.span*.90)*.475);
    return (RZStackPose){side*reach,base-s.rise*(side<0?1:.94),scale*.81,
        0,0,motion?angle:0,1,side,0,0};
}
static RZStackPose walletMiniPose(RZWalletGrid g,long index,double width){
    CGPoint slot=walletSlot(g,index);
    return (RZStackPose){slot.x-width*.5,slot.y,g.w/(width-38),0,0,0,1,0,0,0};
}
static double walletRange(double x,double a,double b){return walletEase((x-a)/(b-a));}
static double walletMix(double a,double b,double t){return a+(b-a)*t;}
static double walletLimit(double x,double limit){return hi(-limit,lo(limit,x));}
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
typedef struct { RZStackPose pose,rate; } RZWalletBody;
typedef struct { CGPoint origin,anchor; RZStackPose start; } RZWalletGrip;
// The centre moves just enough to keep the original local contact point
// exactly under the finger, even if the card was rotating on touch-down.
static RZStackPose walletFollow(RZWalletStack s,RZWalletBody *b,RZWalletGrip grip,CGPoint finger,CGPoint velocity,double dt){
    RZStackPose *p=&b->pose,*v=&b->rate;
    double span=1.605*s.card*grip.start.scale;
    double x=grip.anchor.x*grip.start.scale/span,y=grip.anchor.y*grip.start.scale/span;
    double dx=finger.x-grip.origin.x,dy=finger.y-grip.origin.y;
    double torque=(x*(dy+.046*velocity.y)-y*(dx+.046*velocity.x))/span;
    double reach=walletClamp((fabs(x)+fabs(y)-.055)*3.2);
    walletAngle(&p->roll,&v->roll,grip.start.roll+walletLimit(1.65*reach*torque,.285),dt);
    walletAngle(&p->pitch,&v->pitch,walletLimit(.28*y+.000055*velocity.y,.14),dt);
    walletAngle(&p->yaw,&v->yaw,walletLimit(-.22*x-.000046*velocity.x,.145),dt);
    walletDamp(&p->lift,&v->lift,1,dt,27);
    p->scale=grip.start.scale*(1+.024*(p->lift-grip.start.lift));
    // Once the exposed tab comes out from the other cards, show its face.
    double distance=dx*dx+dy*dy;
    p->face=walletMix(grip.start.face,1,walletRange(distance,6*6,26*26));
    CATransform3D m=walletMatrix(s.card,p->scale,p->pitch,p->yaw,p->roll);
    CGPoint offset=walletProject(m,grip.anchor);
    p->dx=finger.x-offset.x-s.width*.5;p->center=finger.y-offset.y;
    v->dx=velocity.x;v->center=velocity.y;
    return *p;
}
// Only the adjacent exposed edges join a drag. Sliding past an edge transfers
// a little friction; pushing into it transfers more, with bounded travel.
static void walletNudge(RZWalletStack s,RZWalletBody *b,RZStackPose home,RZStackPose grip,CGPoint delta,double dt){
    double dir=home.dx>grip.dx?1:-1;
    double pressure=walletClamp((dir*delta.x-6)/(.42*s.span));
    double dx=walletLimit(delta.x*.075+dir*pressure*s.width*.041,s.width*.055);
    double dy=walletLimit(delta.y*.105-pressure*6,12);
    double w=home.side<0?18:20;
    walletDamp(&b->pose.dx,&b->rate.dx,home.dx+dx,dt,w);
    walletDamp(&b->pose.center,&b->rate.center,home.center+dy,dt,w);
    walletDamp(&b->pose.roll,&b->rate.roll,home.roll+dir*pressure*.058,dt,w-1);
    walletDamp(&b->pose.pitch,&b->rate.pitch,0,dt,w);
    walletDamp(&b->pose.yaw,&b->rate.yaw,0,dt,w);
    walletDamp(&b->pose.scale,&b->rate.scale,home.scale,dt,w);
    walletDamp(&b->pose.lift,&b->rate.lift,pressure*.15,dt,w);
    walletDamp(&b->pose.alpha,&b->rate.alpha,home.alpha,dt,w);
    walletDamp(&b->pose.face,&b->rate.face,home.face,dt,w);
    if(home.side)b->pose.side=home.side;
}
// Keep one- and two-card behaviour bounded; larger fans can be thumbed in
// either direction. A diagonal pull on a rear card brings that account forward.
static long walletLanding(RZWalletStack s,long front,long touched,double displacement,double speed){
    if(s.count<2)return 0;
    double proposed=displacement+walletLimit(speed*.105,1.25*s.stride);
    if(front!=touched&&fabs(displacement)>14)return touched;
    if(fabs(proposed)<s.stride*.29)return front;
    long count=fabs(proposed)>s.stride*1.38&&s.count>4?2:1;
    long next=front+(proposed<0?count:-count);
    return s.count==2?(long)hi(0,lo(1,next)):walletWrap(next,s.count);
}
static RZStackPose walletBlend(RZStackPose a,RZStackPose b,double t){
    return (RZStackPose){
      walletMix(a.dx,b.dx,t),walletMix(a.center,b.center,t),walletMix(a.scale,b.scale,t),
      walletMix(a.pitch,b.pitch,t),walletMix(a.yaw,b.yaw,t),walletMix(a.roll,b.roll,t),
      walletMix(a.alpha,b.alpha,t),t<.5?a.side:b.side,walletMix(a.face,b.face,t),walletMix(a.lift,b.lift,t)};
}
static const double walletLandingSeconds=.36, walletOpenSeconds=.72, walletCloseSeconds=.59;
static double walletElapsed(double start,double target,double duration){
    return walletClamp((target-start)/duration);
}
typedef struct {RZStackPose from,to,rate;int edge,direct;} RZWalletPath;
// Sample absolute elapsed time, not a succession of per-frame tweens. The
// exchanging cards clear each other before the draw order changes at 50%.
static RZStackPose walletSettle(RZWalletStack s,RZWalletPath path,double t){
    if(t<=0)return path.from;
    if(t>=1)return path.to;
    RZStackPose a=path.from,b=path.to;
    double progress=walletEase(t),side=path.edge;
    RZStackPose p=walletBlend(a,b,progress);
    double coast=t*(1-t)*(1-t)*walletLandingSeconds;
    p.dx+=coast*walletLimit(path.rate.dx,3*s.width);
    p.center+=coast*walletLimit(path.rate.center,s.width);
    p.roll+=coast*walletLimit(path.rate.roll,1.9);
    if(path.direct){
        // A manually lifted side card is already in front of its neighbour.
        // Let it land directly; sending it back out would reverse the swipe.
        p.side=b.side?b.side:a.side;
        p.alpha=walletMix(a.alpha,b.alpha,progress);
    }else if(side){
        double arc=sin(3.141592653589793*t);
        double f=arc*arc;
        p.dx=walletMix(p.dx,side*s.span*.490,f);
        p.scale=walletMix(p.scale,s.span*.88/(s.card*1.605),f);
        p.roll=walletMix(p.roll,side*.091,f);
        p.pitch*=1-f;p.yaw*=1-f;
        p.center-=f*(b.face?13:4);
        p.lift+=.55*f;
        p.alpha=a.alpha+(1-a.alpha)*walletRange(t,0,.35);
        p.face=walletClamp(p.face+f);
    }else if(a.side*b.side<0||!a.alpha||!b.alpha){
        // Change the side label only when it is fully covered.
        p.alpha=t<.5?a.alpha*(1-walletRange(t,0,.42)):b.alpha*walletRange(t,.53,1);
    }
    return p;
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
    p.side=source.side;p.face=walletMix(source.face,1,walletRange(t,.34,.46));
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
static int walletInDrop(CGPoint finger,CGPoint center,double width){
    return fabs(finger.x-center.x)<=width*.5&&fabs(finger.y-center.y)<=35;
}
enum { RZWalletCancel, RZWalletSort, RZWalletAskDelete };
static int walletDropAction(int ended,int inside,int visited,int inList){
    if(!ended)return RZWalletCancel;
    if(inside)return RZWalletAskDelete;
    return !visited&&inList?RZWalletSort:RZWalletCancel;
}
// Only used after confirmation and a successful ledger write. The pass
// turns edge-on as it travels into the target. No change to its bounds.
typedef struct {double progress,pitch,scale,alpha;} RZWalletExit;
static RZWalletExit walletExitAt(double seconds,int upward){
    double t=walletClamp(seconds/.34),progress=t*t*(1.6-.6*t);
    return (RZWalletExit){progress,(upward?1:-1)*(.09+1.34*t*t),1-.19*progress,1-walletEase((t-.68)/.32)};
}
