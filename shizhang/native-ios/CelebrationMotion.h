#pragma once
static double partyPhase(double t){return hi(0,lo(1,t));}
static double coinImpact(int n){return .36+.17*n;}
static double coinPhase(double time,int n){return partyPhase(1+(time-coinImpact(n))/.34);}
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
