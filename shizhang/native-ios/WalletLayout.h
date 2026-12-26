#pragma once
// Sizes in points. Preserve an 84 pt minimum for compact cards and let
// overflow scroll on short phones. The bottom bar is outside this budget.
typedef struct {
    double x,y,w,h,gap;
} RZWalletGrid;
static double savingsSpace(double height,double bottom,double card){
    return hi(46,lo(60,height-bottom-188-card-50-14));
}
static RZWalletGrid walletGrid(double width,double height,double first,double bottom,long count){
    double gap=width>=390?10:8,w=(width-38-gap)*.5;
    long rows=(long)hi(1,lo(5,(count+1)/2));
    double usable=height-hi(bottom,88)-first-17;
    double h=lo(w/1.605,hi(84,floor((usable-(rows-1)*gap)/rows)));
    w=h*1.605;
    return (RZWalletGrid){(width-2*w-gap)*.5,first,w,h,gap};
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

// A focused card and a few overlapping name bands. Keep the physical card
// order stable while the gap between two neighbouring headers opens/closes.
typedef struct {
    long count,peers;
    double top,card,band,stride,end;
} RZWalletStack;
// The deck has one stationary viewport. Passes have no variable height,
// scale or internal offsets. The next pass covers its predecessor.
typedef struct {double y;int visible;} RZStackPose;
static RZWalletStack walletStack(double top,double h,double height,double bottom,long count){
    double remaining=height-hi(bottom,78)-top-h-22;
    long peers=count<2?0:(long)lo(count-1,lo(4,hi(1,floor(remaining/54))));
    double band=peers?lo(lo(66,floor(h*.34)-6),hi(50,floor(remaining/peers))):0;
    double overlap=peers?14:0;
    return (RZWalletStack){count,peers,top+4,h,band,h-band-overlap,top+4+h+peers*band-overlap};
}
static double stackOrigin(RZWalletStack s,double position){
    return hi(0,lo(s.count-s.peers-1,position-s.peers/2));
}
static long stackFirst(RZWalletStack s,long focus){
    return (long)stackOrigin(s,focus);
}
static RZStackPose walletPose(RZWalletStack s,long index,double position){
    double p=hi(0,lo(s.count-1,position));
    double first=stackOrigin(s,p);
    double y=s.top+(index-first)*s.band+lo(1,hi(0,index-p))*s.stride;
    return (RZStackPose){y,index>=floor(first)&&y<s.end-.00001};
}
static double walletEdge(RZWalletStack s,double position){
    return (hi(0,lo(s.count-1,position))-position)*s.stride;
}
// Through the middle of a long deck the headers move one band as well.
// Convert positions to and from points so the advancing edge tracks the
// finger at the same speed near either end and while the headers move.
static double walletTravel(RZWalletStack s,double position){
    return position*s.stride+stackOrigin(s,position)*s.band;
}
static double walletPosition(RZWalletStack s,double points){
    double start=(s.peers/2)*s.stride;
    double shift=hi(0,lo(s.count-s.peers-1,(points-start)/(s.stride+s.band)));
    return (points-shift*s.band)/s.stride;
}
static double walletDrag(RZWalletStack s,double start,double delta){
    if(s.count<2)return 0;
    double origin=walletTravel(s,start),end=walletTravel(s,s.count-1),raw=origin-delta;
    double excess=origin-hi(0,lo(end,origin));
    if(excess){
        if(delta*excess>=0&&fabs(delta)<=fabs(excess))return walletPosition(s,raw);
        if(delta*excess<0)raw+=excess*fabs(excess)/hi(.001,14-fabs(excess));
    }
    double edge=hi(0,lo(end,raw)),extra=raw-edge;
    return walletPosition(s,edge+extra*14/(14+fabs(extra)));
}
static long walletStop(RZWalletStack s,double position,double velocity){
    if(s.count<2||position<=0)return 0;
    if(position>=s.count-1)return s.count-1;
    double projected=walletPosition(s,walletTravel(s,position)+velocity*.132);
    double travel=hi(-3,lo(3,projected-position));
    return (long)hi(0,lo(s.count-1,round(position+travel)));
}
static int walletInDrop(CGPoint finger,CGPoint center,double width){
    return fabs(finger.x-center.x)<=width*.5&&fabs(finger.y-center.y)<=35;
}
enum { RZWalletCancel, RZWalletSort, RZWalletAskDelete };
static int walletDropAction(int ended,int folded,int inside,int visited,int inGrid){
    if(!ended)return RZWalletCancel;
    if(inside)return RZWalletAskDelete;
    return !folded&&!visited&&inGrid?RZWalletSort:RZWalletCancel;
}
