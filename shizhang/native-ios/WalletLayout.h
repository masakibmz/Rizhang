#pragma once
typedef struct {double x,y,w,h,gap;} RZWalletGrid;
static double savingsSpace(double height,double bottom,double card){
    return hi(46,lo(60,height-bottom-188-card-50-14));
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
typedef struct {
    long count,peers;
    double top,card,band,stride,end;
    double peak,span,spacing,room;
} RZWalletStack;
typedef struct {long start;double grip;} RZWalletPull;
typedef struct {
    double center,scale,pitch,alpha,tail,depth,header,summary;
    double dx,yaw,roll,lift;
} RZStackPose;
static RZWalletStack walletStack(double top,double h,double height,double bottom,long count){
    double room=height-bottom-top-18;
    long peers=count<2?0:(long)lo(count-1,lo(4,hi(1,floor((room-h)/55))));
    double band=peers?lo(lo(64,floor(h*.34)-4),hi(50,floor((room-h)/peers))):0;
    // Size the hand-off using projected edges. Both cards must be clear
    // of one another when their drawing order changes. Short phones tip
    // further instead of cropping or changing the physical card height.
    double peak=.54,span=0;
    for(int i=0;i<30;i++){
        double near=1/(1+.026*.5);
        span=h*cos(peak)*(near+near/(1+near*sin(peak)/4.6))+15;
        if(span<=room||peak>=1.02)break;
        peak+=.025;
    }
    double spacing=peers>1?hi(0,lo(24,(room-span)/(peers-1))):0;
    return (RZWalletStack){count,peers,top+4,h,band,hi(110,h*.69),top+4+h+peers*band,peak,span,spacing,room};
}
static double stackOrigin(RZWalletStack s,double p){
    return hi(0,lo(s.count-s.peers-1,p-s.peers/2));
}
static double walletEdge(RZWalletStack s,double p){
    return (hi(0,lo(s.count-1,p))-p)*s.stride;
}
static RZStackPose walletDrawnPose(RZWalletStack s,long index,double position,int motion,RZWalletPull pull){
    if(!motion)position=round(position);
    double p=hi(0,lo(s.count-1,position)),d=index-p,distance=fabs(d);
    long a=(long)floor(p);
    double t=p-a,arc=motion?sin(3.141592653589793*t):0;
    double lift=arc*(.5+.5*arc);
    double first=stackOrigin(s,p);
    double middle=hi(0,lo(s.count-s.peers-1,a-(s.peers-1)*.5));
    first+=(middle-first)*lift;
    // Flat, complete passes at rest. Only the pair exchanging places
    // pitches out of the deck. A reversal retraces the same path.
    int up=a>=pull.start,leading=index==(up?a:a+1);
    double pitch=(index==a||index==a+1)?s.peak*arc:0;
    double depth=lo(5,distance);
    double extent=1/(1+.026*depth);
    double scale=motion?extent/(1+extent*sin(pitch)/9.2):1;
    double near=motion?s.card*.5*cos(pitch)*extent:s.card*.5;
    double band=s.band+(s.spacing-s.band)*lift;
    double spread=s.card+(s.span-s.spacing-s.card)*lift;
    double slot=hi(0,lo(s.peers,index-first));
    // Bias the opening toward the hand. The outgoing pass travels
    // first and the following one slips out below it. Leave space for
    // the bottom bar and keep the resting account summary in view.
    double raisedHalf=s.card*.5*cos(s.peak)/(1+.026*.5);
    double topAtPeak=(a-middle)*s.spacing;
    double desired=s.card*.5+(up?a-stackOrigin(s,a):a+1-stackOrigin(s,a+1))*s.band;
    double shift=up?desired-s.stride*.5-topAtPeak-raisedHalf:
                    desired+s.stride*.5-topAtPeak-s.span+raisedHalf;
    double free=s.room-s.span-hi(0,s.peers-1)*s.spacing;
    shift=hi(-48,lo(hi(0,free),shift));
    double edge=s.top+slot*band+walletEdge(s,position)+shift*lift;
    double y=d>0?edge+spread-near:edge+near;
    double exposed=walletClamp(1+lo(index-first,first+s.peers-index));
    double alpha=walletEase(exposed*4);
    // Keep the material opaque. Hide lettering as an exposed edge
    // closes, before a neighbouring pass cuts through the glyphs.
    double readable=walletEase((exposed*band-41)/12);
    double header=index<a?readable:1;
    double tail=walletEase((d-.76)/.16)*(index>a+1?readable:1);
    double summary=1-walletEase((d-.52)/.19);
    double grip=hi(-1,lo(1,pull.grip)),tilt=leading?arc:0;
    return (RZStackPose){y,scale,d>0?pitch:-pitch,alpha,tail,depth,header,summary,
        4*grip*tilt,-.083*grip*tilt,(up?-1:1)*.028*grip*tilt,leading?lift:.22*lift};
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
// Slot crossings have a little hysteresis to avoid shuffling under a
// stationary finger. The initial grab offset stays neutral.
static double walletSortFirst(RZWalletStack s,double first,long index){
    return hi(0,lo(s.count-1-s.peers,lo(index,hi(first,index-s.peers))));
}
static long walletSortFocus(RZWalletStack s,double first,long front){
    if(first<=0&&front<=s.peers/2)return front;
    if(first>=s.count-s.peers-1&&front>=s.count-s.peers-1+s.peers/2)return front;
    return (long)hi(0,lo(s.count-1,first+s.peers/2));
}
static long walletSortIndex(RZWalletStack s,long focus,double y,long old){
    if(s.count<2)return 0;
    double first=stackOrigin(s,focus);
    double top=s.top+(focus-first)*s.band,foot=top+s.card;
    // A whole card and an exposed header are different-sized drop areas.
    // Match the visible slot under the finger, including after edge scroll.
    double row=focus;
    if(y<top)row=focus-.5+(y-top)/s.band;
    else if(y>foot)row=focus+.5+(y-foot)/s.band;
    if(fabs(row-old)<.57)return old;
    return (long)hi(first,lo(first+s.peers,round(row)));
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
