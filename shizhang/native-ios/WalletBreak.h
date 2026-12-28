#pragma once
// One captured texture, a ragged moving edge and a fixed grid of grains.
// Coordinates are in card points and do not depend on screen refresh rate.
enum { RZDustColumns=108, RZDustRows=67, RZDustCount=RZDustColumns*RZDustRows };
static const double walletBreakSeconds=.90;
static double shardNoise(unsigned index,unsigned salt){
    unsigned n=0x9e3779b9u*(index+1)+salt*0x85ebca6bu;
    n=(n^(n>>16))*0x7feb352du;n=(n^(n>>15))*0x846ca68bu;
    return ((n^(n>>16))&65535)/65535.;
}
typedef struct {double delay,life,dx,dy,size;} RZGrain;
static double walletDustEdge(double x){
    return sin(x*.043)*.036+sin(x*.124)*.018+cos(x*.66)*.014;
}
static RZGrain walletGrain(int i,double w){
    double x=((i%RZDustColumns+.5)/RZDustColumns-.5)*w;
    double y=(i/RZDustColumns+.5)/RZDustRows;
    return (RZGrain){lo(.59,walletClamp((1-y+walletDustEdge(x)+shardNoise(i,0)*.05)*.54)),
        .23+shardNoise(i,1)*.18,(shardNoise(i,2)-.5)*154+x*.16,
        12+shardNoise(i,3)*105,(.45+.79*shardNoise(i,4))*w/RZDustColumns};
}
