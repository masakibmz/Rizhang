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
// A fan of landscape cards. The apparent depth comes from overlapping
// flat faces about a common pivot, with no Y-axis fold at the hand-off.
typedef struct {
    long count,peers;
    double top,card,span,band,stride,end,rail,width;
} RZWalletStack;
typedef struct {long start;double grip;} RZWalletPull;
typedef struct {
    double dx,center,scale,pitch,yaw,roll,alpha,depth,face,lift;
} RZStackPose;
static RZWalletStack walletStack(double top,double h,double height,double bottom,long count){
    double width=h*1.605+38,room=height-bottom-top-16;
    double rail=count>3&&room>=400?66:0;
    double span=count<=1?width-38:lo(width*.858,hi(width*.74,(room-rail-86)*1.605));
    double cardHeight=span/1.605;
    long peers=(long)hi(0,lo(room-rail-cardHeight>=142?2:1,count-1));
    double band=peers?lo(width*.166,(room-rail-cardHeight-27)/peers):0;
    double inset=hi(12,(room-rail-cardHeight-peers*band)*.44);
    return (RZWalletStack){count,peers,top+inset,h,span,band,hi(135,span*.89),top+room,rail,width};
}
static double walletEdge(RZWalletStack s,double p){
    return (hi(0,lo(s.count-1,p))-p)*s.stride;
}
// Behind the selected pass, expose only two readable account headers.
// Fill the second slot from the same side at the ends of the account list.
static long walletRank(RZWalletStack s,long index,long focus){
    if(index==focus)return 0;
    long next=focus+1<s.count?focus+1:focus-1;
    if(index==next)return 1;
    long other=focus==0?2:focus==s.count-1?focus-2:focus-1;
    return index==other?2:3;
}
static RZStackPose walletDrawnPose(RZWalletStack s,long index,double position,int motion,RZWalletPull pull){
    if(s.count<=1)return (RZStackPose){0,s.top+s.card*.5,1,0,0,0,1,0,1,0};
    if(!motion)position=round(position);
    double p=hi(0,lo(s.count-1,position));
    long a=(long)floor(p),b=(long)lo(s.count-1,a+1);
    double t=p-a,blend=walletEase(t);
    long rankA=walletRank(s,index,a),rankB=walletRank(s,index,b);
    double from=lo(s.peers,rankA),to=lo(s.peers,rankB);
    double depth=from+(to-from)*blend;
    double visible=rankA<=s.peers&&rankB<=s.peers?1:0;
    // Keep the rear ink opaque against the moving cards. At the
    // half-way frame a fading duplicate must not show through a balance.
    if(!visible){
        double phase=rankA<=s.peers?t:rankB<=s.peers?1-t:1;
        visible=1-walletEase((phase-.08)/.26);
    }
    double angleA=rankA==1?.045:rankA==2?-.047:0;
    double angleB=rankB==1?.045:rankB==2?-.047:0;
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
        y+=(base-y-9)*lift;
        theta+=(side*.095-.023*hi(-1,lo(1,pull.grip))-theta)*lift;
        face=hi(face,walletEase((lift-.08)/.6));
        // A pass entering a one-header deck is revealed from underneath
        // the foreground card. It is opaque before the hand-off.
        if(rankA<=s.peers&&rankB<=s.peers)visible=1;
        else visible=walletEase((rankA<=s.peers?1-t:t)*6);
    }
    return (RZStackPose){dx+walletEdge(s,position),y,scale,0,0,theta,visible,depth,face,lift};
}
static RZStackPose walletPose(RZWalletStack s,long index,double position,int motion){
    return walletDrawnPose(s,index,position,motion,(RZWalletPull){0,0});
}
static double walletDrag(RZWalletStack s,double start,double delta){
    if(s.count<2)return 0;
    double origin=start*s.stride,end=(s.count-1)*s.stride,raw=origin-delta;
    double excess=origin-hi(0,lo(end,origin));
    if(excess){
        if(delta*excess>=0&&fabs(delta)<=fabs(excess))return raw/s.stride;
        if(delta*excess<0)raw+=excess*fabs(excess)/hi(.001,14-fabs(excess));
    }
    double edge=hi(0,lo(end,raw)),extra=raw-edge;
    return (edge+extra*14/(14+fabs(extra)))/s.stride;
}
static long walletStop(RZWalletStack s,double position,double velocity){
    if(s.count<2||position<=0)return 0;
    if(position>=s.count-1)return s.count-1;
    double travel=hi(-3,lo(3,velocity*.14/s.stride));
    return (long)hi(0,lo(s.count-1,round(position+travel)));
}
// Velocity is in cards per second. A flick coasts under drag, then a
// damped spring catches the chosen pass. Integrate in small, bounded steps.
typedef struct {double position,rate,goal;} RZDeckMotion;
static int walletStep(RZDeckMotion *m,double seconds){
    double remaining=lo(.05,seconds);
    while(remaining>0){
        double dt=lo(remaining,1./240.),dx=m->goal-m->position;
        remaining-=dt;
        // Limit the spring force, not the velocity, across a long throw.
        // Friction then slows a fast flick smoothly into the landing.
        double accel=315*hi(-.66,lo(.66,dx))-31*m->rate;
        m->rate=hi(-8,lo(8,m->rate+accel*dt));
        m->position+=m->rate*dt;
        if((m->goal-m->position)*dx<0)m->rate=hi(-.65,lo(.65,m->rate));
    }
    if(fabs(m->goal-m->position)<.0008&&fabs(m->rate)<.025){
        m->position=m->goal;m->rate=0;return 1;
    }
    return 0;
}
// Inertia in the free edge of a held card. The grip itself never lags.
static void walletAngle(double *angle,double *rate,double target,double dt){
    double remaining=lo(dt,.05);
    while(remaining>0){
        double step=lo(remaining,1./240.);
        *rate+=(400*(target-*angle)-28*(*rate))*step;
        *angle+=*rate*step;
        remaining-=step;
    }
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
