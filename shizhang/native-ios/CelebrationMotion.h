#pragma once
static double partyPhase(double t){return hi(0,lo(1,t));}
static long savingsAmountAt(long initial,long final,double elapsed){
    if(elapsed<=0)return initial;
    if(elapsed>=.48)return final;
    double left=1-elapsed/.48;
    return initial+(long)round((final-initial)*(1-left*left*left));
}
static double savingsProgress(long saved,long target){
    return target>0?partyPhase((double)saved/target):0;
}
typedef struct {double x,y,tilt,scale,alpha;} RZRibbonBit;
static RZRibbonBit confettiAt(long n,double elapsed,double radius){
    double t=hi(0,elapsed-.012*(n%6)),phase=n*2.39996323;
    double vx=cos(phase)*radius*(1.22+.12*(n%5));
    double vy=sin(phase)*128-135-17*(n%8);
    double drag=t/(1+.6*t);
    double opacity=partyPhase(t*13)*partyPhase((1.05+.04*(n%4)-t)*3.4);
    return (RZRibbonBit){cos(phase)*28+vx*drag,vy*t+255*t*t,
        phase*57+t*(n%2?-355:436),.45+.55*fabs(cos(phase+t*8)),opacity};
}
