#pragma once
#import "ReportData.h"
#import "ReportShape.h"

static void rzArc(UIBezierPath *path,RZRibbon s,double a,double b,double edge,BOOL clockwise){
    if(!s.radius||s.bend<.002){
        [path addLineToPoint:rzAt(s,b,edge)];return;
    }
    [path addArcWithCenter:(CGPoint){s.x,s.y} radius:s.fit*(s.radius+edge)
                startAngle:rzAngle(s,a)-circle*.25 endAngle:rzAngle(s,b)-circle*.25 clockwise:clockwise];
}
static UIBezierPath *rzSector(RZRibbon s,double u,double v,double expansion,double scale){
    double t=s.progress,lift=6.8*scale*expansion*(1-t);
    double outer=s.edge+lift,inner=-s.edge-lift*.18;
    double gap=lo(.016/circle*(1-t),.15*(v-u));u+=gap;v-=gap;
    double outRate=s.length+outer*s.bend,inRate=s.length+inner*s.bend;
    double limit=lo((v-u)*inRate/2.5,s.edge);
    double a=lo(limit,interpolate(6*scale,u<=.001?4:0,t));
    double b=lo(limit,interpolate(6*scale,v>=.999?9:0,t));
    UIBezierPath *p=[UIBezierPath bezierPath];
    [p moveToPoint:rzAt(s,u,outer-a)];
    [p addQuadCurveToPoint:rzAt(s,u+a/outRate,outer) controlPoint:rzAt(s,u,outer)];
    rzArc(p,s,u+a/outRate,v-b/outRate,outer,YES);
    [p addQuadCurveToPoint:rzAt(s,v,outer-b) controlPoint:rzAt(s,v,outer)];
    [p addLineToPoint:rzAt(s,v,inner+b)];
    [p addQuadCurveToPoint:rzAt(s,v-b/inRate,inner) controlPoint:rzAt(s,v,inner)];
    rzArc(p,s,v-b/inRate,u+a/inRate,inner,NO);
    [p addQuadCurveToPoint:rzAt(s,u,inner+b) controlPoint:rzAt(s,u,inner)];
    [p closePath];return p;
}
static NSString *shortBar(long value){
    if(Hidden)return @"•••";
    if(!value)return @"—";
    if(fabs((double)value)>=1000000)return F(@"%.1f万",value/1000000.);
    return value%100?decimal(value):F(@"%ld",value/100);
}
@interface RZSlice:NSObject{
 @public NSString *key;
 UIColor *ink;
 UIImageView *icon;
 double weight,lift,opacity,w0,w1,l0,l1,o0,o1,from,to;
}
@end
@implementation RZSlice @end
@interface RZGraph:UIView{
 @public NSArray *data,*dates,*parts;
 NSInteger active;
 BOOL income;
 NSString *highlight;
 double progress;
 UIButton *clear;
 @private
 NSArray *pieces,*stacks;
 double previous,aim,began,duration,focusBegan,focusDuration;
 double reading,read0,read1,maxBar,heights[6],oldHeights[6],newHeights[6];
 CADisplayLink *timer;
 UILabel *centerLabel,*price,*countLabel,*months[6],*values[6],*trendTitle,*trendNote;
 UIView *readout;
 BOOL configured;
}
- (void)retarget:(NSString *)key duration:(double)time;
- (void)switchGraph:(BOOL)bars;
- (void)finishAnimations;
@end
@implementation RZGraph
- (void)prepare{
   double w=W(self),h=H(self),d=h*.51;
   readout=block(self,box((w-d)*.5,(h-d)*.5,d,d),alpha(ORANGE,.045),d/2);
   readout.layer.cornerCurve=@"circular";readout.layer.borderColor=alpha(ORANGE,.10).CGColor;readout.layer.borderWidth=.75;
   readout.userInteractionEnabled=NO;
   centerLabel=label(readout,box(d*.07,d*.5-43,d*.86,22),@"",14,.28,MUTED,1);
   price=label(readout,box(d*.025,d*.5-21,d*.95,42),@"",lo(26,d*.185),.57,INK,1);
   countLabel=label(readout,box(d*.06,d*.5+20,d*.88,22),@"",13,.12,MUTED,1);
   trendTitle=label(self,box(5,6,102,26),@"近六个月",16,.4,INK,0);
   trendNote=label(self,box(110,6,w-116,26),@"",13,.19,MUTED,2);
   for(long j=0;j<6;j++){
       months[j]=label(self,box(0,0,w/6,24),@"",13,.32,MUTED,1);
       values[j]=label(self,box(0,0,w/6-2,21),@"",12,.25,MUTED,1);
   }
}
- (double)xForColumn:(long)index{return W(self)*(index+.5)/6;}
- (double)barWidth{return lo(34,W(self)*.09);}
- (void)layoutGraph{
    double w=W(self),h=H(self),scale=h/280,t=progress;
    double opacity=1-phaseRZ(t,.015,.255);
    readout.alpha=opacity;readout.transform=transform(0,.90+.1*opacity,0,0);
    clear.alpha=highlight?opacity:0;
    trendTitle.alpha=trendNote.alpha=phaseRZ(t,.42,.96);
    for(long j=0;j<6;j++){
        double k=j==active?trendTitle.alpha:[self siblingPhase:j];
        double x=[self columnCenter:j phase:k];
        months[j].center=(CGPoint){x,h-18};
        values[j].center=(CGPoint){x,h-56-heights[j]};
        months[j].alpha=values[j].alpha=k;
    }
    double sumV=0,pos=0;
    for(RZSlice *p in pieces)sumV+=p->weight;
    for(RZSlice *p in pieces){
        double span=sumV>0?p->weight/sumV:0;
        p->from=pos;p->to=pos+span;pos+=span;
        double angle=(p->from+p->to)*circle*.5,r=(102+p->lift*3.4)*scale;
        p->icon.center=(CGPoint){w*.5+r*sin(angle),h*.5-r*cos(angle)};
        p->icon.alpha=unitRZ((span*circle-.25)/.125)*p->opacity*(1-phaseRZ(t,.012,.145));
        p->icon.transform=transform(0,1+.11*p->lift,0,0);
    }
    [self setNeedsDisplay];
}
- (double)siblingPhase:(long)j{
    double d=fabs((double)(j-active));
    return phaseRZ(progress,.38+d*.048,.82+d*.036);
}
- (double)columnCenter:(long)j phase:(double)k{
    return interpolate([self xForColumn:j],[self xForColumn:active],.34*(1-k));
}
- (void)retarget:(NSString *)key duration:(double)time{
    if(!readout)[self prepare];
    highlight=key;
    NSMutableArray *all=[NSMutableArray new];
    maxBar=1;
    for(NSDictionary *month in data){
        [all addObject:reportSlices(month,key)];
        maxBar=hi(maxBar,N(month[@"net"]));
    }
    stacks=all;parts=all[active];NSDictionary *current=data[active];
    double total=N(current[@"total"]);
    NSDictionary *pick=key?current[@"groups"][key]:nil;
    NSMutableArray *next=pieces?[pieces mutableCopy]:[NSMutableArray new];
    for(RZSlice *p in next){p->w1=p->l1=p->o1=0;}
    for(NSDictionary *g in parts){
        NSString *name=g[@"name"];
        RZSlice *p=nil;
        for(RZSlice *candidate in next)if(EQ(candidate->key,name)){p=candidate;break;}
        if(!p){
            p=[RZSlice new];p->key=name;p->ink=rgb(dialInk(name));
            NSString *mark=RZLibrary[@"marks"][standardLabel(name)];
            UIImage *im=mark?[UIImage imageNamed:F(@"rz-%@",mark)]:nil;
            if(!im)im=symbol(EQ(name,remainingKey)?@"ellipsis":iconName(name),17);
            double side=H(self)*.07;
            p->icon=picture(self,box(0,0,side,side),[im imageWithTintColor:WHITE renderingMode:1],0);
            [next addObject:p];
        }
        if(EQ(key,name))pick=g;
        p->w1=N(g[@"v"])/hi(1,total);
        p->l1=EQ(name,key)?1:0;p->o1=!key||p->l1?1:.38;
    }
    pieces=[next sortedArrayUsingComparator:^NSComparisonResult(RZSlice *a,RZSlice *b){
        long x=dialOrder(a->key),y=dialOrder(b->key);
        return x==y?[a->key compare:b->key]:x<y?-1:1;
    }];
    for(RZSlice *p in pieces){
        p->w0=configured?p->weight:p->w1;p->l0=p->lift;p->o0=configured?p->opacity:p->o1;
    }
    read1=pick?N(pick[@"v"]):N(current[@"net"]);read0=configured?reading:read1;
    NSString *title=pick?reportTitle(key,income):income?@"本月收入":@"本月支出";
    NSUInteger n=[(NSArray *)(pick?pick[@"rows"]:current[@"included"]) count];
    centerLabel.text=title;centerLabel.textColor=pick?rgb(dialInk(key)):MUTED;
    price.textColor=receiptTint(income);
    countLabel.text=pick&&read1>0?F(@"%.1f%% · %lu 笔",100*read1/hi(1,total),n):n?F(@"共 %lu 笔",n):@"暂无记录";
    self.accessibilityLabel=F(@"%@，%@，%@",title,money((long)read1),countLabel.text);
    trendNote.text=F(@"%@年 · %@",prefix(dates[active],4),pick?F(@"%@ %@",title,money((long)read1)):income?@"收入":@"支出");
    for(long j=0;j<6;j++){
        long value=N(data[j][@"net"]);
        newHeights[j]=value>0?hi(6,value/maxBar*(H(self)-104)):3;
        oldHeights[j]=configured?heights[j]:newHeights[j];
        months[j].text=F(@"%ld月",N(piece(dates[j],5,2)));
        months[j].textColor=values[j].textColor=j==active?ORANGE:MUTED;
        values[j].text=shortBar(value);
    }
    configured=YES;focusDuration=easeOn()?time:0;focusBegan=CACurrentMediaTime();
    [self runAnimation];
}
- (void)drawRect:(CGRect)rect{
    double w=W(self),h=H(self),scale=h/280,t=progress;
    double u=phaseRZ(t,.01,.88),dial=1-phaseRZ(t,.015,.255),bars=phaseRZ(t,.42,.96);
    double bw=[self barWidth],floorY=h-40;
    if(dial>0){
        double r=102*scale;
        UIBezierPath *track=[UIBezierPath bezierPathWithOvalInRect:box(w*.5-r,h*.5-r,r*2,r*2)];
        track.lineWidth=44*scale;[alpha(MUTED,(parts.count?.035:.14)*dial) setStroke];[track stroke];
        UIBezierPath *ticks=[UIBezierPath bezierPath];
        for(int i=0;i<96;i++){
            double a=i*circle/96;
            [ticks moveToPoint:(CGPoint){w*.5+130*scale*sin(a),h*.5-130*scale*cos(a)}];
            [ticks addLineToPoint:(CGPoint){w*.5+133*scale*sin(a),h*.5-133*scale*cos(a)}];
        }
        ticks.lineWidth=1.45*scale;[alpha(MUTED,.34*dial) setStroke];[ticks stroke];
    }
    if(bars>0){
        UIBezierPath *guides=[UIBezierPath bezierPath];guides.lineWidth=.65;
        for(long i=0;i<=4;i++){
            double y=floorY-i*(h-104)*.25;
            [guides moveToPoint:(CGPoint){3,y}];[guides addLineToPoint:(CGPoint){w-3,y}];
        }
        [alpha(MUTED,.18*bars) setStroke];[guides stroke];
    }
    for(long j=0;j<6;j++){
        BOOL main=j==active;
        if(main&&parts.count)continue;
        double a=main?bars:[self siblingPhase:j];
        if(a<=0)continue;
        double x=[self columnCenter:j phase:a],bh=heights[j]*(.13+.87*a);
        RZRibbon bar=rzFlat(x,floorY-bh*.5,bw,bh);
        double pos=0,total=hi(1,N(data[j][@"total"]));
        NSArray *stack=stacks[j];
        if(!stack.count){
            [alpha(ORANGE,a*(main?.92:.32)) setFill];
            [[UIBezierPath bezierPathWithRoundedRect:box(x-bw*.5,floorY-bh,bw,bh) cornerRadius:lo(7,bh*.5)] fill];
        }
        for(NSDictionary *part in stack){
            double end=pos+N(part[@"v"])/total;
            UIBezierPath *p=rzSector(bar,pos,end,0,scale);
            NSString *key=part[@"name"];
            double opacity=!highlight?.53:EQ(highlight,key)?.97:.22;
            [alpha(rgb(dialInk(key)),opacity*a) setFill];[p fill];
            [alpha(WHITE,.24*a) setStroke];p.lineWidth=.45;[p stroke];pos=end;
        }
    }
    double bh=heights[active];
    RZRibbon band=rzProject(w,h,[self xForColumn:active],floorY-bh*.5,bw,bh,u);
    for(RZSlice *p in pieces){
        if(p->to-p->from<.000001||p->opacity<=0)continue;
        double opacity=p->opacity;
        if(u<1){
            RZRibbon depth=band;depth.y+=2.4*(1-u)*scale;
            [alpha(p->ink,.72*opacity) setFill];
            [rzSector(depth,p->from,p->to,p->lift,scale) fill];
        }
        UIBezierPath *path=rzSector(band,p->from,p->to,p->lift,scale);
        [alpha(p->ink,opacity) setFill];[path fill];
        [alpha(WHITE,opacity*.32) setStroke];path.lineWidth=interpolate(1.15,.35,u);[path stroke];
    }
}
- (void)paintAt:(double)now{
    if(duration>0){
        double k=unitRZ((now-began)/duration);
        progress=interpolate(previous,aim,k);
        if(k>=1){progress=aim;duration=0;}
    }
    double k=focusDuration>0?unitRZ((now-focusBegan)/focusDuration):1;
    double f=focusEase(k);
    for(RZSlice *p in pieces){
        p->weight=interpolate(p->w0,p->w1,f);
        p->lift=interpolate(p->l0,p->l1,f);
        p->opacity=interpolate(p->o0,p->o1,f);
    }
    for(int j=0;j<6;j++)heights[j]=interpolate(oldHeights[j],newHeights[j],f);
    double next=interpolate(read0,read1,f);
    if(!price.text.length||round(next)!=round(reading)||k==1)price.text=money((long)round(next));
    reading=next;
    if(k>=1){
        focusDuration=0;
        if(pieces.count!=parts.count){
            NSMutableArray *visible=[NSMutableArray new];
            for(RZSlice *p in pieces){
                if(p->w1>0)[visible addObject:p];else [p->icon removeFromSuperview];
            }
            pieces=visible;
        }
    }
    [self layoutGraph];
    if(!duration&&!focusDuration){[timer invalidate];timer=nil;}
}
- (void)frameUpdate:(CADisplayLink *)link{[self paintAt:CACurrentMediaTime()];}
- (void)finishAnimations{
    if(duration>0)progress=aim;
    duration=focusDuration=0;
    if(configured)[self paintAt:0];
    [timer invalidate];timer=nil;
}
- (void)didMoveToWindow{
    [super didMoveToWindow];
    if(!self.window)[self finishAnimations];
}
- (void)runAnimation{
    if(!self.window||!easeOn()){[self finishAnimations];return;}
    [self paintAt:CACurrentMediaTime()];
    if(timer||(!duration&&!focusDuration))return;
    timer=[CADisplayLink displayLinkWithTarget:self selector:@selector(frameUpdate:)];
    [timer addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
}
- (void)switchGraph:(BOOL)bars{
    previous=progress;aim=bars?1:0;began=CACurrentMediaTime();
    duration=hi(.106,fabs(aim-previous)*.560);[self runAnimation];
}
- (NSString *)sectorAt:(CGPoint)p inner:(double)inner{
    double x=p.x-W(self)*.5,y=p.y-H(self)*.5,r=(x*x+y*y)*280*280/(H(self)*H(self));
    if(r<inner*inner||r>140*140)return nil;
    double f=atan2(x,-y)/circle;if(f<0)f+=1;
    for(RZSlice *s in pieces)if(f>=s->from&&f<s->to&&s->w1>0)return s->key;
    return nil;
}
- (long)columnAt:(CGPoint)p{return (long)lo(5,hi(0,floor(p.x*6/W(self))));}
- (NSString *)barPartAt:(CGPoint)p{
    long j=[self columnAt:p];
    if(fabs(p.x-[self xForColumn:j])>[self barWidth]*.5)return nil;
    double u=(H(self)-40-p.y)/hi(1,heights[j]);
    if(u<0||u>1)return nil;
    double pos=0,total=hi(1,N(data[j][@"total"]));
    for(NSDictionary *g in stacks[j]){pos+=N(g[@"v"]);if(u<=pos/total)return g[@"name"];}
    return nil;
}
@end
