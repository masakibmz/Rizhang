#pragma once
// Sizes in points. Preserve an 84 pt minimum for compact cards and let
// overflow scroll on short phones. The bottom bar is outside this budget.
typedef struct {
    double x,y,w,h,gap;
} RZWalletGrid;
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
