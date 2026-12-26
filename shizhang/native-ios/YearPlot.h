#pragma once
// The annual ring describes twelve months in total. Its trend uses one
// separate bar per calendar month, with an independently movable readout.
@interface RZYearPlot:UIView{
    UIView *plot,*bars[12],*zero;
    UILabel *months[12],*title,*amount;
    UIColor *color;
    NSInteger points[12];
    NSInteger selected;
    double baseline;
}
- (void)show:(NSDictionary *)series title:(NSString *)name month:(NSInteger)month tint:(UIColor *)ink animated:(BOOL)animated;
- (void)selectMonth:(NSInteger)month;
- (void)reveal:(double)fraction;
@end
@implementation RZYearPlot
- (instancetype)initWithFrame:(CGRect)frame{
    self=[super initWithFrame:frame];if(!self)return nil;
    self.userInteractionEnabled=NO;
    double w=W(self),h=H(self),pitch=w/12;
    title=label(self,box(2,6,w*.41,28),@"",16,.44,INK,0);
    amount=label(self,box(w*.41+6,6,w*.59-8,28),@"",15,.36,INK,2);
    amount.font=[UIFont monospacedDigitSystemFontOfSize:15 weight:.36];
    amount.minimumScaleFactor=.54;
    plot=block(self,box(0,53,w,h-94),CLEAR,0);
    for(int j=0;j<=4;j++)
        block(plot,box(1,(H(plot)-.5)*j/4,w-2,.5),alpha(MUTED,.18),0);
    zero=block(plot,box(0,0,w,1),alpha(MUTED,.45),0);
    for(NSInteger i=0;i<12;i++){
        bars[i]=block(plot,box(i*pitch,0,pitch,0),CLEAR,0);
        months[i]=label(self,box(i*pitch,h-34,pitch,24),F(@"%ld月",(long)i+1),w<335?11:12,.25,MUTED,1);
        months[i].clipsToBounds=YES;roundView(months[i],9);
    }
    return self;
}
- (void)selectMonth:(NSInteger)month{
    selected=(NSInteger)lo(11,hi(0,month));
    amount.text=F(@"%ld月  %@",(long)selected+1,money(points[selected]));
    amount.textColor=color;
    self.accessibilityLabel=F(@"%@，%@",title.text,amount.text);
    for(int i=0;i<12;i++){
        months[i].textColor=i==selected?ORANGE:MUTED;
        months[i].backgroundColor=i==selected?selectionTint():CLEAR;
        bars[i].backgroundColor=points[i]?color:MUTED;
        bars[i].alpha=i==selected?1:points[i]?.54:.21;
    }
}
- (void)show:(NSDictionary *)series title:(NSString *)name month:(NSInteger)month tint:(UIColor *)ink animated:(BOOL)animated{
    title.text=name;color=ink;
    double high=0,low=0;
    for(int i=0;i<12;i++){
        points[i]=N(series[F(@"%02d",i+1)]);
        high=hi(high,points[i]);low=lo(low,points[i]);
    }
    [self selectMonth:month];
    RZYearScale scale=yearScale(W(plot),H(plot),low,high);
    baseline=scale.zero;
    [UIView animateWithDuration:animated&&easeOn()?.21:0 animations:^{
        self->zero.center=(CGPoint){W(self->plot)*.5,scale.zero};
        for(int i=0;i<12;i++){
            RZYearColumn col=yearColumn(scale,i,self->points[i]);
            self->bars[i].frame=box(col.x,col.y,col.width,col.height);
            roundView(self->bars[i],lo(5,col.height*.5));
        }
    }];
}
- (void)reveal:(double)fraction{
    self.alpha=fraction;
    double progress=.12+.88*fraction;
    plot.transform=(CGAffineTransform){1,0,0,progress,0,(baseline-H(plot)*.5)*(1-progress)};
}
@end
