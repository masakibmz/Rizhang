#pragma once
// One clipped Voronoi cell per fragment. All construction is done once
// before the animation. Coordinates are expressed in card heights.
enum { RZShardCount=45, RZShardVertices=RZShardCount+4 };
static const double walletBreakSeconds=.57;
typedef struct {
    CGPoint point[RZShardVertices];
    int count;
    double left,top,right,bottom;
} RZShardShape;
typedef struct {double delay,vx,vy,spin,tumble,life;} RZShard;
typedef struct {double x,y,roll,pitch,alpha;} RZShardPose;
static double shardNoise(unsigned index,unsigned salt){
    unsigned n=0x9e3779b9u*(index+1)+salt*0x85ebca6bu;
    n=(n^(n>>16))*0x7feb352du;n=(n^(n>>15))*0x846ca68bu;
    return ((n^(n>>16))&65535)/65535.;
}
static CGPoint walletSeed(int index){
    return (CGPoint){(index%9+.06+.88*shardNoise(index,0))*1.605/9,
                     (index/9+.06+.88*shardNoise(index,1))/5};
}
static RZShardShape walletCell(int index){
    CGPoint seed=walletSeed(index);
    RZShardShape cell={{{0,0},{1.605,0},{1.605,1},{0,1}},4,1.605,1,0,0};
    for(int i=0;i<RZShardCount;i++){
        if(i==index)continue;
        CGPoint other=walletSeed(i),out[RZShardVertices];
        double x=other.x-seed.x,y=other.y-seed.y;
        double mid=.5*((other.x+seed.x)*x+(other.y+seed.y)*y);
        int next=0;
        CGPoint a=cell.point[cell.count-1];double d=a.x*x+a.y*y-mid;
        for(int j=0;j<cell.count;j++){
            CGPoint b=cell.point[j];double e=b.x*x+b.y*y-mid;
            if((d<=0)!=(e<=0)){
                double t=d/(d-e);
                out[next++]=(CGPoint){walletMix(a.x,b.x,t),walletMix(a.y,b.y,t)};
            }
            if(e<=0)out[next++]=b;
            a=b;d=e;
        }
        cell.count=next;
        for(int j=0;j<next;j++)cell.point[j]=out[j];
    }
    for(int i=0;i<cell.count;i++){
        CGPoint p=cell.point[i];
        cell.left=lo(cell.left,p.x);cell.top=lo(cell.top,p.y);
        cell.right=hi(cell.right,p.x);cell.bottom=hi(cell.bottom,p.y);
    }
    return cell;
}
// A small impulse spreads from the contacting edge. Each piece flies
// freely with a constant downward acceleration after the crack reaches it.
static RZShard walletShard(int index,CGPoint origin){
    CGPoint seed=walletSeed(index);
    double dx=seed.x-origin.x,dy=seed.y-origin.y;
    double delay=lo(.088,(fabs(dx)*.041+fabs(dy)*.063));
    return (RZShard){delay,dx*.98+(shardNoise(index,2)-.5)*1.65,
        dy*.93-.55-shardNoise(index,3)*.99,
        (shardNoise(index,4)-.5)*11,(shardNoise(index,5)-.5)*15,
        .32+.154*shardNoise(index,6)};
}
static RZShardPose walletShardAt(RZShard s,double seconds,double height){
    double t=hi(0,seconds-s.delay);
    return (RZShardPose){height*t*s.vx,height*t*(s.vy+7.4*t),t*s.spin,t*s.tumble,
        1-walletRange(t,s.life*.38,s.life)};
}
