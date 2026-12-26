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
    double h=floor(lo(w/1.605,hi(84,(usable-(rows-1)*gap)/rows)));
    return (RZWalletGrid){19,first,w,h,gap};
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
typedef struct {double y,h,scale,face,alpha;} RZStackPose;
static RZWalletStack walletStack(double top,double h,double height,double bottom,long count){
    double remaining=height-hi(bottom,78)-top-h-22;
    long peers=count<2?0:(long)lo(count-1,lo(4,hi(1,floor(remaining/54))));
    double band=peers?lo(67,hi(50,floor(remaining/peers))):0;
    return (RZWalletStack){count,peers,top+4,h,band,hi(92,h-band-6),top+4+h+peers*band};
}
static long stackFirst(RZWalletStack s,long focus){
    return (long)hi(0,lo(s.count-s.peers-1,focus-s.peers/2));
}
static RZStackPose walletRest(RZWalletStack s,long index,long focus){
    long first=stackFirst(s,focus);
    long slot=(long)hi(0,lo(s.peers,index-first));
    int live=index>=first&&index<=first+s.peers;
    double full=focus==index;
    double y=s.top+slot*s.band+(index>focus?s.card-s.band-6:0);
    if(!live)y=index<first?s.top:s.end-s.band;
    double h=full?s.card:s.band+(slot<s.peers?20:0);
    return (RZStackPose){y,h,1-.025*lo(4,fabs((double)index-focus)),full,live?1:0};
}
static RZStackPose walletPose(RZWalletStack s,long index,double position){
    double p=hi(0,lo(s.count-1,position)),edge=position-p;
    long a=(long)floor(p),b=(long)lo(s.count-1,a+1);
    double t=p-a,q=t*t*(3-2*t);
    RZStackPose x=walletRest(s,index,a),y=walletRest(s,index,b);
    return (RZStackPose){x.y+(y.y-x.y)*t-edge*s.stride,
        x.h+(y.h-x.h)*t,x.scale+(y.scale-x.scale)*q,
        x.face+(y.face-x.face)*t,x.alpha+(y.alpha-x.alpha)*q};
}
static double walletDrag(RZWalletStack s,double start,double delta){
    if(s.count<2)return 0;
    double raw=start-delta/s.stride,bound=hi(0,lo(s.count-1,raw)),extra=(raw-bound)*s.stride;
    return bound+extra*14/(14+fabs(extra))/s.stride;
}
static long walletStop(RZWalletStack s,double position,double velocity){
    if(s.count<2||position<=0)return 0;
    if(position>=s.count-1)return s.count-1;
    double travel=hi(-3,lo(3,velocity*.132/s.stride));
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
static double stackTextAlpha(double visible){return hi(0,lo(1,(visible-127)/32));}
static double stackChipAlpha(double visible,double full,double width){
    return hi(0,lo(1,(visible-82-full*.34-width*.077)/12));
}
