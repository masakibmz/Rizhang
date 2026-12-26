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
// A bank card has one physical aspect ratio in the grid, fan and detail.
// In the fan we turn the long edge upright and pivot the whole hand about
// a point below the cards. Individual faces still composite in 2D.
static CATransform3D walletFanMatrix(double h,double scale,double pitch,double yaw,double roll){
    CATransform3D m=walletMatrix(h*1.605,scale,pitch,yaw,roll);
    return (CATransform3D){-m.m21,-m.m22,0,-m.m24,m.m11,m.m12,0,m.m14,0,0,1,0,0,0,0,1};
}
typedef struct {
    long count,peers;
    double top,card,span,band,stride,end,rail,width;
} RZWalletStack;
typedef struct {long start;double grip;} RZWalletPull;
typedef struct {
    double dx,center,scale,pitch,yaw,roll,alpha,depth,face,lift;
} RZStackPose;
static RZWalletStack walletStack(double top,double h,double height,double bottom,long count){
    double w=h*1.605+38,room=height-bottom-top-16;
    long peers=(long)hi(0,lo(4,count-1));
    double rail=count>3&&room>=366?66:0;
    double span=count==1?h:lo(w*.8,(room-14-rail)/1.21);
    double inset=count==1?8:hi(12,(room-rail-span*1.18)*.46);
    double band=lo(65,w*.147);
    return (RZWalletStack){count,peers,top+inset,h,span,band,hi(94,span*.39),top+room,rail,w};
}
static double walletEdge(RZWalletStack s,double p){
    return (hi(0,lo(s.count-1,p))-p)*s.stride;
}
static double fanAngle(double distance){
    double near=lo(1,distance),far=hi(0,distance-1);
    return near*.182+far*.139;
}
static RZStackPose walletDrawnPose(RZWalletStack s,long index,double position,int motion,RZWalletPull pull){
    if(s.count<=1)return (RZStackPose){0,s.top+s.card*.5,1,0,0,0,1,0,1,0};
    if(!motion)position=round(position);
    double p=hi(0,lo(s.count-1,position)),d=index-p;
    double distance=fabs(d),side=d<0?-1:1,depth=lo(2.75,distance);
    double alpha=1-walletEase((distance-2)/.72);
    double theta=fanAngle(depth),radius=s.span*.605;
    double offset=side*radius*sin(theta);
    double drop=radius*(1-cos(theta))+s.span*.082*depth;
    double scale=s.span/(1.605*s.card)*(1-.064*depth);
    double pitch=.034*depth,yaw=-side*.082*depth,roll=side*theta;
    double turn=motion?sin(3.141592653589793*(p-floor(p))):0;
    double spread=turn*turn;
    // Cards on either side of an exchange clear one another before the
    // paint order switches. The rest of the fan follows the same arc.
    double active=walletEase((1.12-distance)/.62);
    double open=spread*active;
    double grip=hi(-1,lo(1,pull.grip));
    double tilt=walletEase(1-distance)*turn;
    if(motion){
        double separation=lo(s.width*.233,s.span*.289);
        offset+=side*(separation-radius*sin(fanAngle(.5)))*open;
        yaw-=side*.77*open;
        pitch+=turn*active*(.095+.036*grip);
        roll+=side*.039*open-.035*grip*tilt;
        drop-=s.span*.074*open;
        scale*=1-.055*open;
    }else{
        // With reduced motion the selection changes in discrete steps.
        pitch=yaw=roll=0;
        offset=side*depth*s.band*.81;
    }
    double left=lo(2,p),right=lo(2,s.count-1-p);
    double bias=(left-right)*lo(17,s.width*.038)*(1-spread);
    double edge=walletEdge(s,position);
    double face=1-walletEase((distance-.51)/.38);
    double lift=lo(1,open*(index==pull.start?1:.63)+fabs(edge)/36);
    return (RZStackPose){offset+bias+edge,s.top+s.span*.5+drop,scale,pitch,yaw,roll,alpha,depth,face,lift};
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
