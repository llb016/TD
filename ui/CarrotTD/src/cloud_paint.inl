    void cloudDetails(QPainter& p){
        p.save();
        const int wave=qMin(frame.totalWaves,frame.wave+int(frame.canNextWave));
        for(int lane=0;lane<2;lane++){
            const auto c=screenPosition({9.5,lane?6.:3.});
            const bool open=(wave%2==1)==(lane==0);
            p.save();p.translate(c);
            Art::round(p,{-129,-24,258,53},8,QColor("#63432d"),QColor("#683f24"),2);
            QLinearGradient sky(0,-22,0,23);
            sky.setColorAt(0,QColor("#2676b1"));sky.setColorAt(1,QColor("#88e0ff"));
            p.fillRect(QRectF(-126,-21,252,45),sky);
            p.setBrush(QColor("#d5f5ff"));p.setPen(Qt::NoPen);
            for(int i=0;i<8;++i)p.drawEllipse(QPointF(-107.+30*i,17.+3*sin(frame.clock+i)),18.,7.);
            for(int j=0;j<12;j++){
                double x=-125+21*j;
                if(!open && j>0 && j<11)continue;
                Art::round(p,{x,-23,20,46},3,QColor("#d68037"),QColor("#824123"),1.5);
                Art::round(p,{x+1,-21,18,35},2,QColor("#ffb95a"));
                p.setPen(QPen(QColor("#e88b35"),1.5));
                p.drawLine(QPointF(x+6,-15),QPointF(x+6,8));
            }
            for(int side:{-1,1}){
                p.setPen(QPen(QColor("#754327"),5));p.drawLine(-126,side*22,126,side*22);
                p.setPen(QPen(QColor("#ffdf87"),2));p.drawLine(-126,side*22-1,126,side*22-1);
                for(int x:{-125,125})Art::round(p,{x-5.,side*22.-6,11,12},4,QColor("#ffe097"),QColor("#904421"),2);
            }
            if(!open){
                Art::round(p,{-43,-14,86,27},12,QColor("#215c83"),QColor("#a4f2ff"),1.5);
                Art::label(p,{-43,-14,86,27},"折桥收起",14,QColor("#fffcec"),700);
            }else for(int x:{-78,0,78}){
                p.setPen(QPen(QColor("#fff8c9"),4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                p.drawPolyline(QPolygonF{{x-5.,-7},{x+4.,0},{x-5.,7}});
            }
            p.restore();
        }
        for(const auto& anchor:frame.faults)if(anchor.label){
            QPainterPath area;
            for(const auto& f:frame.faults)if(f.cluster==anchor.cluster){
                auto c=screenPosition(f.cell);
                QPainterPath tile;tile.addRect(QRectF(c-QPointF(29.5,29),QSizeF(59,58)));
                area=area.united(tile);
            }
            const auto mid=screenPosition(anchor.cell);
            p.save();
            if(!anchor.down){
                p.setPen(QPen(QColor("#dc3a16"),3));p.setBrush(QColor(255,103,15,110+int(62*sin(frame.clock*14))));
                p.drawPath(area);
                p.setClipPath(area);p.setPen(QPen(QColor("#7f341e"),3));
                for(auto& f:frame.faults)if(f.cluster==anchor.cluster){
                    p.save();p.translate(screenPosition(f.cell));
                    p.drawPolyline(QPolygonF{{-20,-29},{-5,-11},{-11,-6},{8,9},{2,14},{18,29}});
                    p.drawPolyline(QPolygonF{{8,9},{15,-3},{28,-7}});
                    p.restore();
                }
            }else{
                p.setPen(QPen(QColor("#714629"),4));p.setBrush(QColor("#54301c"));p.drawPath(area);
                p.setClipPath(area);
                auto bounds=area.boundingRect();
                QLinearGradient sky(0,bounds.top(),0,bounds.bottom());
                sky.setColorAt(0,QColor("#18487b"));sky.setColorAt(1,QColor("#7fe2ff"));
                p.setPen(QPen(QColor("#b67537"),3));p.setBrush(sky);p.drawPath(area.translated(0,7));
                p.setPen(Qt::NoPen);p.setBrush(QColor(217,252,255,196));
                for(double x=bounds.left();x<=bounds.right()+12;x+=16)
                    p.drawEllipse(QPointF(x,bounds.bottom()-4+5*sin(x*.12+frame.clock)),14.,10.);
                p.setClipping(false);
                p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#ffdf91"),2));p.drawPath(area);
                Art::round(p,{mid.x()-17,mid.y()-12,34,25},11,QColor(21,58,88,208));
                Art::label(p,{mid.x()-17,mid.y()-12,34,25},QString::number(qCeil(anchor.restoreAt-frame.clock)),17,Qt::white,800);
            }
            p.restore();
        }
        p.restore();
    }

