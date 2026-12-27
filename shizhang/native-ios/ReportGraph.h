#pragma once
#import "ReportData.h"
#import "ReportShape.h"
#import "YearPlot.h"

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
    // The shrinking seam must not change which two corners are rounded.
    BOOL first=u<.000001,last=v>.999999;
    double gap=lo(.016/circle*(1-t),.15*(v-u))*rzSeamScale(s,v-u);u+=gap;v-=gap;
    double outRate=s.length+outer*s.bend,inRate=s.length+inner*s.bend;
    double limit=lo((v-u)*inRate/2.5,s.edge);
    double a=lo(limit,interpolate(6*scale,first?4:0,t));
    double b=lo(limit,interpolate(6*scale,last?9:0,t));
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
    if(fabs((double)value)>=1.e10)return F(@"%.1f亿",value/1.e10);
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
 @public NSArray *data,*dates,*parts,*summaryLabels;
 NSInteger active,yearMonth;
 BOOL income,annual;
 NSDictionary *selection;
 NSString *highlight;
 UIButton *clear;
 @private
 RZChartMotion motion;
 NSArray *pieces,*stacks,*stackSource;
 RZChartPose pose;
 RZRibbon band;
 double aim,updatedAt,focusBegan,focusDuration,rise[6];
 double maxBar,heights[6],oldHeights[6],newHeights[6];
 CADisplayLink *timer;
 RZRollingAmount *price;
 UILabel *centerLabel,*countLabel,*months[6],*values[6],*trendTitle,*trendNote;
 UIView *readout;
 UIBezierPath *track,*ticks,*guides;
 RZYearPlot *yearPlot;
 BOOL configured;
}
- (void)retarget:(NSString *)key duration:(double)time;
- (void)switchGraph:(BOOL)bars;
- (void)finishAnimations;
- (void)selectYearMonth:(NSInteger)month;
- (BOOL)switching;
@end
@implementation RZGraph
- (void)prepare{
   double w=W(self),h=H(self),d=h*.51;
   readout=block(self,box((w-d)*.5,(h-d)*.5,d,d),alpha(ORANGE,.045),d/2);
   readout.layer.cornerCurve=@"circular";readout.layer.borderColor=alpha(ORANGE,.10).CGColor;readout.layer.borderWidth=.75;
   readout.userInteractionEnabled=NO;
   centerLabel=label(readout,box(d*.07,d*.5-43,d*.86,22),@"",14,.28,MUTED,1);
   price=rollingAmount(readout,box(d*.025,d*.5-21,d*.95,42),lo(26,d*.185),INK,1);
   countLabel=label(readout,box(d*.06,d*.5+20,d*.88,22),@"",13,.12,MUTED,1);
   if(annual){
       yearPlot=[[RZYearPlot alloc]initWithFrame:self.bounds];[self addSubview:yearPlot];
       return;
   }
   trendTitle=label(self,box(5,6,102,26),@"近六个月",16,.4,INK,0);
   trendNote=label(self,box(110,6,w-116,26),@"",13,.19,MUTED,2);
   for(long j=0;j<6;j++){
       months[j]=label(self,box(0,0,w/6,24),@"",13,.32,MUTED,1);
       values[j]=amountLabel(self,box(0,0,w/6-2,21),@"",12,.25,MUTED,1);
   }
}
- (double)xForColumn:(long)index{return W(self)*(index+.5)/6;}
- (double)barWidth{return lo(34,W(self)*.09);}
- (void)selectYearMonth:(NSInteger)month{
    yearMonth=month;[yearPlot selectMonth:month];
    if(aim==1)self.accessibilityLabel=yearPlot.accessibilityLabel;
}
- (void)layoutGraph{
    double h=H(self),scale=h/280,t=motion.position,bw=[self barWidth],bh=heights[active];
    BOOL empty=parts.count==0;
    pose=rzChartPose(t,empty);
    if(annual){
        // No single month is the annual total. Collapse the whole ring
        // before raising the independent January-to-December columns.
        pose=(RZChartPose){0,annualDial(t),1-phaseRZ(t,0,.36),0,0,0};
        [yearPlot reveal:annualBars(t)];
    }
    band=rzProject(W(self),h,[self xForColumn:active],h-40-bh*.5,bw,bh,pose.unroll);
    readout.alpha=pose.dial;readout.transform=transform(0,.90+.1*pose.dial,0,0);
    clear.alpha=highlight?pose.dial:0;
    if(!annual){
        trendTitle.alpha=trendNote.alpha=pose.title;
        for(long j=0;j<6;j++){
            double x=[self xForColumn:j];
            rise[j]=rzColumnRise(t,j-active,empty,band,x,bw);
            double visible=pose.labels*phaseRZ(rise[j],.55,1);
            months[j].center=(CGPoint){x,h-18+3*(1-visible)};
            values[j].center=(CGPoint){x,h-56-heights[j]+4*(1-visible)};
            months[j].alpha=values[j].alpha=visible;
        }
    }
    double sumV=0,pos=0;
    for(RZSlice *p in pieces)sumV+=p->weight;
    for(RZSlice *p in pieces){
        double span=sumV>0?p->weight/sumV:0;
        p->from=pos;p->to=pos+span;pos+=span;
        if(pose.icons>0)p->icon.center=rzAt(band,(p->from+p->to)*.5,p->lift*3.4*scale*(1-pose.unroll));
        double room=span*circle*102;
        p->icon.alpha=phaseRZ(room,13,18)*p->opacity*pose.icons;
        if(p->icon.alpha>0)p->icon.transform=transform(0,lo(1,room/24)*(1+.11*p->lift),0,0);
    }
    [self setNeedsDisplay];
}
- (void)updatePieces:(NSArray *)groups total:(double)total{
    if(groups==parts)return;
    parts=groups;
    NSMutableArray *next=pieces?[pieces mutableCopy]:[NSMutableArray new];
    NSMutableDictionary *byName=[NSMutableDictionary new];
    for(RZSlice *p in next){p->w1=0;byName[p->key]=p;}
    for(NSDictionary *g in parts){
        NSString *name=g[@"name"];
        RZSlice *p=byName[name];
        if(!p){
            p=[RZSlice new];p->key=name;p->ink=rgb(dialInk(name));
            NSString *mark=RZLibrary[@"marks"][standardLabel(name)];
            UIImage *im=mark?[UIImage imageNamed:F(@"rz-%@",mark)]:nil;
            if(!im)im=symbol(iconName(name),17);
            double side=H(self)*.07;
            p->icon=picture(self,box(0,0,side,side),[im imageWithTintColor:WHITE renderingMode:1],0);
            [next addObject:p];
        }
        p->w1=N(g[@"v"])/hi(1,total);
    }
    pieces=[next sortedArrayUsingComparator:^NSComparisonResult(RZSlice *a,RZSlice *b){
        long x=dialOrder(a->key),y=dialOrder(b->key);
        return x==y?[a->key compare:b->key]:x<y?-1:1;
    }];
}
- (void)retarget:(NSString *)key duration:(double)time{
    if(!readout)[self prepare];
    highlight=key;
    // All rings and bars share the same immutable per-period partitions.
    if(stackSource!=data){
        NSMutableArray *base=[NSMutableArray new];maxBar=1;
        for(NSDictionary *summary in data){
            [base addObject:reportSlices(summary)];
            maxBar=hi(maxBar,N(summary[@"net"]));
        }
        stacks=base;stackSource=data;
    }
    NSDictionary *current=data[active];
    double total=N(current[@"total"]);
    [self updatePieces:stacks[active] total:total];
    selection=reportSection(current,key);
    NSDictionary *pick=selection;
    for(RZSlice *p in pieces){
        p->l1=p->w1>0&&EQ(p->key,key)?1:0;
        // A narrow slice still needs contrast when a neighbour is selected.
        double dim=p->w1<.02?.60:.38;
        p->o1=p->w1<=0?0:(!key||p->l1?1:dim);
        p->w0=configured?p->weight:p->w1;p->l0=p->lift;p->o0=configured?p->opacity:p->o1;
    }
    NSInteger read1=pick?N(pick[@"v"]):N(current[@"net"]);
    [price moveTo:read1];
    for(RZRollingAmount *item in summaryLabels)[item resume];
    NSString *title=pick?reportTitle(key,income):annual?(income?@"全年收入":@"全年支出"):(income?@"本月收入":@"本月支出");
    NSUInteger n=[(NSArray *)(pick?pick[@"rows"]:current[@"included"]) count];
    centerLabel.text=title;centerLabel.textColor=pick?INK:MUTED;
    price.textColor=receiptTint(income);
    countLabel.text=pick&&read1>0?F(@"%.1f%% · %lu 笔",100*read1/hi(1,total),n):n?F(@"共 %lu 笔",n):@"暂无记录";
    self.accessibilityLabel=F(@"%@，%@，%@",title,money((long)read1),countLabel.text);
    if(annual){
        [yearPlot show:(pick?:current)[@"series"] title:title month:yearMonth tint:pick?rgb(dialInk(key)):receiptTint(income) animated:configured&&aim==1];
        if(aim==1)self.accessibilityLabel=yearPlot.accessibilityLabel;
    }else{
      trendNote.text=F(@"%@年 · %@",prefix(dates[active],4),pick?F(@"%@ %@",title,money((long)read1)):income?@"收入":@"支出");
      for(long j=0;j<6;j++){
        long value=N(data[j][@"net"]);
        newHeights[j]=value>0?hi(6,value/maxBar*(H(self)-104)):3;
        oldHeights[j]=configured?heights[j]:newHeights[j];
        months[j].text=F(@"%ld月",N(piece(dates[j],5,2)));
        months[j].textColor=values[j].textColor=j==active?ORANGE:MUTED;
        rollAmount(values[j],shortBar(value),newHeights[j]>=oldHeights[j]);
      }
    }
    configured=YES;focusDuration=easeOn()?time:0;focusBegan=CACurrentMediaTime();
    [self runAnimation];
}
- (void)drawRect:(CGRect)rect{
    double w=W(self),h=H(self),scale=h/280;
    double u=pose.unroll,dial=pose.dial,bars=pose.guides;
    double bw=[self barWidth],floorY=h-40;
    // The chart is recreated when the viewport width changes. Keep the
    // invariant paths for its entire lifetime, including a reversed morph.
    if(!track){
        double r=102*scale;
        track=[UIBezierPath bezierPathWithOvalInRect:box(w*.5-r,h*.5-r,r*2,r*2)];
        track.lineWidth=44*scale;
        ticks=[UIBezierPath bezierPath];
        for(int i=0;i<96;i++){
            double a=i*circle/96;
            [ticks moveToPoint:(CGPoint){w*.5+130*scale*sin(a),h*.5-130*scale*cos(a)}];
            [ticks addLineToPoint:(CGPoint){w*.5+133*scale*sin(a),h*.5-133*scale*cos(a)}];
        }
        ticks.lineWidth=1.45*scale;
        guides=[UIBezierPath bezierPath];guides.lineWidth=.65;
        for(long i=0;i<=4;i++){
            double y=floorY-i*(h-104)*.25;
            [guides moveToPoint:(CGPoint){3,y}];[guides addLineToPoint:(CGPoint){w-3,y}];
        }
    }
    if(dial>0){
        [alpha(MUTED,(parts.count?.035:.14)*dial) setStroke];[track stroke];
        [alpha(MUTED,.34*dial) setStroke];[ticks stroke];
    }
    if(bars>0){
        [alpha(MUTED,.18*bars) setStroke];[guides stroke];
    }
    for(long j=0;!annual&&j<6;j++){
        BOOL main=j==active;
        if(main&&parts.count)continue;
        double a=rise[j];
        if(a<=0||heights[j]*a<.1)continue;
        double x=[self xForColumn:j],bh=heights[j]*a;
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
            double seam=rzSeamScale(bar,end-pos);
            if(seam>0){[alpha(WHITE,.24*a*seam) setStroke];p.lineWidth=.45;[p stroke];}
            pos=end;
        }
    }
    for(RZSlice *p in pieces){
        if(p->to<=p->from||p->opacity<=0)continue;
        double opacity=p->opacity*(annual?dial:1);
        if(opacity<=0)continue;
        if(u<1){
            RZRibbon depth=band;depth.y+=2.4*(1-u)*scale;
            [alpha(p->ink,.72*(1-u)*opacity) setFill];
            [rzSector(depth,p->from,p->to,p->lift,scale) fill];
        }
        UIBezierPath *path=rzSector(band,p->from,p->to,p->lift,scale);
        [alpha(p->ink,opacity) setFill];[path fill];
        double seam=rzSeamScale(band,p->to-p->from);
        if(seam>0){
            [alpha(WHITE,opacity*.32*seam) setStroke];path.lineWidth=interpolate(1.15,.35,u);[path stroke];
        }
    }
}
- (void)paintAt:(double)now{
    if([self switching]){
        motion=rzAdvanceChart(motion,aim,now-updatedAt);
        updatedAt=hi(updatedAt,now);
    }
    double k=focusDuration>0?unitRZ((now-focusBegan)/focusDuration):1;
    double f=focusEase(k);
    for(RZSlice *p in pieces){
        p->weight=interpolate(p->w0,p->w1,f);
        p->lift=interpolate(p->l0,p->l1,f);
        p->opacity=interpolate(p->o0,p->o1,f);
    }
    if(!annual)for(int j=0;j<6;j++)heights[j]=interpolate(oldHeights[j],newHeights[j],f);
    [price paint:f];
    for(RZRollingAmount *item in summaryLabels)[item paint:f];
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
    if(![self switching]&&!focusDuration){[timer invalidate];timer=nil;}
}
- (BOOL)switching{return motion.position!=aim;}
- (void)frameUpdate:(CADisplayLink *)link{
    if(timer!=link)return;
    if(!self.window||!easeOn()){[self finishAnimations];return;}
    [self paintAt:link.targetTimestamp];
}
- (void)finishAnimations{
    motion=(RZChartMotion){aim,0};focusDuration=0;
    if(configured)[self paintAt:0];
    [timer invalidate];timer=nil;
}
- (void)didMoveToWindow{
    [super didMoveToWindow];
    if(!self.window)[self finishAnimations];
}
- (void)runAnimation{
    if(!self.window||!easeOn()){[self finishAnimations];return;}
    [self paintAt:hi(updatedAt,CACurrentMediaTime())];
    if(timer||(![self switching]&&!focusDuration))return;
    timer=motionClock(self,@selector(frameUpdate:));
}
- (void)switchGraph:(BOOL)bars{
    if(configured&&[self switching])[self paintAt:hi(updatedAt,CACurrentMediaTime())];
    aim=bars?1:0;
    if(!configured){motion=(RZChartMotion){aim,0};return;}
    if(annual)self.accessibilityLabel=bars?yearPlot.accessibilityLabel:F(@"%@，%@，%@",centerLabel.text,price.accessibilityLabel,countLabel.text);
    if(![self switching])motion.velocity=0;
    updatedAt=hi(updatedAt,CACurrentMediaTime());
    [self runAnimation];
}
- (NSString *)sectorAt:(CGPoint)p inner:(double)inner{
    double x=p.x-W(self)*.5,y=p.y-H(self)*.5,r=(x*x+y*y)*280*280/(H(self)*H(self));
    if(r<inner*inner||r>140*140)return nil;
    double f=atan2(x,-y)/circle;if(f<0)f+=1;
    for(RZSlice *s in pieces)if(f>=s->from&&f<s->to&&s->w1>0)return s->key;
    return nil;
}
- (long)columnAt:(CGPoint)p{return reportColumn(W(self),p.x,annual?12:6);}
- (NSString *)barPartAt:(CGPoint)p{
    if(annual)return nil;
    long j=[self columnAt:p];
    if(fabs(p.x-[self xForColumn:j])>[self barWidth]*.5)return nil;
    double u=(H(self)-40-p.y)/hi(1,heights[j]);
    if(u<0||u>1)return nil;
    double pos=0,total=hi(1,N(data[j][@"total"]));
    for(NSDictionary *g in stacks[j]){pos+=N(g[@"v"]);if(u<=pos/total)return g[@"name"];}
    return nil;
}
@end
