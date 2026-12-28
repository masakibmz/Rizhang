#pragma once
// Prebind a short day in full. On long days and months, only recycle a
// paper after it has moved at least three positions away from the centre.
enum { RZReelCapacity=7 };
static long reelWindowStart(long selected,long count){
    long max=count-RZReelCapacity;
    if(max<=0)return 0;
    long first=selected-RZReelCapacity/2;
    return first<0?0:first>max?max:first;
}
// Snap the projected coast to a real item. Limit travel on long statements.
static double reelTarget(double now,double nativeGoal,double step,long count){
    if(count<2||step<=0)return 0;
    double limit=(count-1)*step;
    double goal=hi(now-step*12,lo(now+step*12,nativeGoal));
    return hi(0,lo(limit,round(goal/step)*step));
}
// The wheel may spring at its ends independently of the enclosing page.
// Keep the visible displacement below 12 pt even on a large pull.
static double reelEdge(double excess){
    return excess*12/(12+fabs(excess));
}

// Touch coordinates and velocity are measured in the fixed viewport.
typedef struct {
    double startX,startY,lastY,offset,time,velocity,lastMotion;
    int moved,noTap;
} RZReelDrag;
static RZReelDrag reelBegin(double x,double y,double offset,double time,int stopping){
    return (RZReelDrag){x,y,y,offset,time,0,time,0,stopping};
}
static double reelMove(RZReelDrag *d,double x,double y,double time,double step,long count,int elastic){
    if(count<2||step<=0)return 0;
    if(fabs(x-d->startX)>8)d->noTap=1;
    if(!d->moved&&fabs(y-d->startY)<3)return d->offset;
    double delta=d->lastY-y;
    if(delta==0)return d->offset;
    double dt=hi(.004,time-d->time),v=hi(-9000,lo(9000,delta/dt));
    // Ignore sub-point lift jitter in the velocity estimate only. A real
    // reversal must take effect immediately, even on a very fast flick.
    if(!d->moved||dt>.07||(v*d->velocity<0&&fabs(delta)>=3))d->velocity=v;
    else{
        double weight=dt/(dt+.014);
        if(dt<.025&&fabs(delta)<1.5)weight*=.24;
        d->velocity+=(v-d->velocity)*weight;
    }
    d->lastMotion=d->time=time;d->lastY=y;d->moved=d->noTap=1;
    double end=step*(count-1);
    double edge=d->offset-hi(0,lo(end,d->offset));
    double raw=d->offset+delta;
    // Inward travel always starts at the visible edge, with no stored slack.
    if(edge*delta<0&&fabs(delta)<=fabs(edge))return d->offset=raw;
    // Invert the spring only for another outward pull. This keeps behaviour
    // independent of the sampling rate, including a re-grab mid-return.
    if(edge*delta>0)raw+=edge*fabs(edge)/hi(.001,12-fabs(edge));
    double bounded=hi(0,lo(end,raw));
    d->offset=bounded+(elastic?reelEdge(raw-bounded):0);
    return d->offset;
}
static double reelReleaseVelocity(RZReelDrag d,double now,double limit){
    if(!d.moved||d.offset<0||d.offset>limit)return 0;
    double freshness=hi(0,lo(1,(.080-(now-d.lastMotion))/.054));
    return d.velocity*freshness;
}
static double reelDestination(double offset,double v,double step,long count){
    // Short movements stay precise. A quick flick can travel through a day.
    double horizon=.115+.09*lo(1,fabs(v)/1850);
    return reelTarget(offset,offset+v*horizon,step,count);
}
typedef struct {double start,goal,began,duration,slope;} RZReelGlide;
static RZReelGlide reelGlide(double from,double goal,double speed,double step,double now){
    double distance=fabs(goal-from),along=(goal-from)*speed>0?fabs(speed):0;
    double time=lo(.55,.17+.074*distance/hi(1,step));
    if(along>0)time=hi(.085,lo(time,2.8*distance/along));
    double slope=lo(3,along*time/hi(.001,distance));
    return (RZReelGlide){from,goal,now,time,slope};
}
static double reelAt(RZReelGlide g,double now){
    double t=hi(0,lo(1,(now-g.began)/g.duration)),u=1-t;
    // A single monotone cubic with the release velocity at the start and
    // zero velocity at the final receipt. No subsequent correction pass.
    return g.goal+(g.start-g.goal)*u*u*(1+(2-g.slope)*t);
}
static int reelLandingFrame(RZReelGlide g,double now,double position,double step){
    return g.began+g.duration-now<=.010&&fabs(position-g.goal)<=step*.01;
}
