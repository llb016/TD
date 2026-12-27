    void bossField(QPainter& p){
        double t=frame.clock;
        for(const auto& b:frame.bosses){
        if(!b.stage)continue;
        p.save();
        if(b.skill==3 && (b.cast>0 || b.grid>0)){
            auto c=screenPosition(b.zone.topLeft());
            auto end=screenPosition(b.zone.topRight());
            QColor ink=b.grid>0?QColor("#6332c7"):QColor("#ae428f");
            Art::round(p,{c.x()-29,c.y()-29,end.x()-c.x()+58,58},12,QColor(80,29,167,95),ink,4);
            for(int i=0;i<2;i++){
                QPolygonF wire;
                for(int j=0;j<=42;j++)wire<<QPointF(c.x()-24+(end.x()-c.x()+48)*j/42,c.y()+(i?24:-24)+5*sin(17*j+int(t*15)));
                p.setPen(QPen(ink,6));p.drawPolyline(wire);p.setPen(QPen(QColor("#b9ffff"),2));p.drawPolyline(wire);
            }
            double x=(c.x()+end.x())/2;
            Art::round(p,{x-80,c.y()-57,160,25},9,ink);
            Art::label(p,{x-80,c.y()-57,160,25},b.cast>0?"转动翼台躲避":QString("攻速 −40%   %1s").arg(b.grid,0,'f',1),15,Qt::white,800);
        }
        if(b.skill==4 && b.cast>0){
            for(auto& e:frame.enemies)if(e.kind==MonsterKind::Boss){
                QVector<QPoint> cells;
                for(auto& tower:frame.towers)cells<<tower.cell;
                std::stable_sort(cells.begin(),cells.end(),[&](QPoint a,QPoint z){
                    return QLineF(a,e.position).length()<QLineF(z,e.position).length();
                });
                for(int i=0;i<qMin(2,int(cells.size()));i++){
                    p.save();p.translate(screenPosition(cells[i]));p.rotate(t*100);
                    p.setPen(QPen(QColor("#f83780"),4));p.setBrush(Qt::NoBrush);
                    for(int j=0;j<4;j++){p.rotate(90);p.drawArc(QRectF(-31,-31,62,62),0,960);}
                    p.restore();
                }
            }
        }
        if(b.skill==2 && (b.cast>0 || b.pending)){
            auto c=screenPosition(map.spawns[b.lane]);p.translate(c);
            p.scale(1,.65);p.rotate(t*100);
            for(int i=0;i<6;i++){
                p.rotate(60);p.setPen(QPen(QColor("#d4ff8c"),2));p.setBrush(QColor(10,179,108,144));
                p.drawEllipse(QRectF(-11,-58,22,44));
            }
        }
        p.restore();
        }
    }
    void bossAura(QPainter& p,const Enemy& e){
        const auto* state=frame.bossFor(e);if(!state)return;
        const auto& b=*state;double t=frame.clock;
        auto c=screenPosition(e.position);
        p.save();p.translate(c);
        if(b.cast>0){
            double u=1-b.cast/2.5;
            QColor tint=Chiefs::tones[b.skill];
            p.save();p.scale(1,.56);p.rotate(90*t);
            for(int i=0;i<8;i++){
                p.rotate(45);p.setPen(QPen(tint,4));p.setBrush(Qt::NoBrush);
                p.drawArc(QRectF(-57,-57,114,114),0,32*16);
                Art::star(p,{48,0},5,QColor("#fffdda"));
            }
            p.restore();
            for(int i=0;i<12;i++){
                double a=i*3.883+t*3,v=fmod(t*1.2+i*.316,1.);
                QPointF q(cos(a)*(74-37*v),sin(a)*27-47*v);
                if(b.skill==1)Chiefs::stone(p,q,3+5*v);
                else Art::star(p,q,3+4*v,i%2?tint:QColor("#fffcea"));
            }
            p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#462137"),7));p.drawEllipse(QPointF(),42,42);
            p.setPen(QPen(tint,4));p.drawArc(QRectF(-42,-42,84,84),90*16,int(-5760*(1-u)));
            double y=c.y()<114?55:-89;
            Art::round(p,{-42,y,84,23},11,QColor("#522340"),tint,1.5);
            Art::label(p,{-42,y,84,23},QString("蓄力 %1").arg(b.cast,0,'f',1),15,Qt::white,800);
        }
        if(b.armor>0){
            p.setBrush(QColor(255,183,45,50));p.setPen(QPen(QColor("#fff58e"),3));p.drawEllipse(QPointF(),42,42);
            for(int i=0;i<9;i++){double a=t+i*.698;Chiefs::stone(p,{41*cos(a),41*sin(a)},8);}
        }
        if(b.stun>0)for(int i=0;i<3;i++){double a=t*7+i*2.094;Art::star(p,{32*cos(a),-45+9*sin(a)},8,QColor("#fff55a"));}
        p.restore();
    }
    void bossFx(QPainter& p,const Spark& s,QPointF c,double u){
        p.save();p.translate(c);p.setOpacity(1-u*u);
        bool victory=s.type=="defeat",quake=s.type=="quake",leaf=s.type=="sprout";
        QColor tint=quake?QColor("#e673ff"):leaf?QColor("#67ffae"):s.type=="interrupt"?QColor("#74fdff"):Chiefs::tones[frame.boss.stage];
        if(s.type=="shock"){
            QPolygonF bolt;auto v=screenPosition(s.a)-c;
            for(int i=0;i<=10;i++)bolt<<v*(i*.1)+QPointF(0,14*sin(i*2.7+int(u*13))*sin(i*.31416));
            p.setPen(QPen(QColor("#a031ba"),7));p.drawPolyline(bolt);
            p.setPen(QPen(Qt::white,2));p.drawPolyline(bolt);
        }else{
            double r=(quake?186:88)*(1-pow(1-u,3))+4;
            p.save();p.scale(1,quake?.62:.86);
            QRadialGradient g({},r);g.setColorAt(0,Qt::transparent);tint.setAlpha(45);g.setColorAt(.78,tint);
            tint.setAlpha(205);g.setColorAt(1,tint);p.setBrush(g);
            p.setPen(QPen(tint.lighter(150),4));p.drawEllipse(QPointF(),r,r);
            p.setBrush(Qt::NoBrush);p.setPen(QPen(tint,2));p.drawEllipse(QPointF(),r*.79,r*.79);p.restore();
            for(int i=0;i<16;i++){
                double a=i*2.4+u*.45;
                QPointF q(cos(a)*r*(.6+.15*(i%4)),sin(a)*r*.6-(victory?68:28)*sin(u*3.14));
                if(victory && i%2){
                    p.setPen(QPen(QColor("#d77a21"),2));p.setBrush(QColor("#ffef55"));
                    p.drawEllipse(q,3+5*qAbs(cos(u*10+i)),9.);Art::star(p,q,4,Qt::white);
                }else if(s.type=="shards" || s.type=="plating")Chiefs::stone(p,q,9*(1-u));
                else Art::star(p,q,(i%3+3)*(2-u),i%2?tint:QColor("#fffedd"));
            }
        }
        p.restore();
    }
    void bossPanel(QPainter& p){
        int row=0;
        for(const auto& b:frame.bosses){
            if(!b.stage)continue;
            const Enemy* target=nullptr;
            for(const auto& e:frame.enemies)if(e.kind==MonsterKind::Boss && e.id.toInt()==b.id && e.health>0){target=&e;break;}
            if(!target)continue;
            const auto& e=*target;
            auto tone=Chiefs::tones[b.stage];
            QString status=b.entry>0?"首领来袭":b.used?"技能已用":"生命降至 65% 时蓄力";
            if(b.cast>0)status=Chiefs::skills[b.skill]+QString("   集火破招  %1%").arg(qMin(100,int(100*b.damage/(.08*e.maxHealth))));
            else if(b.stun>0)status="打断成功  ·  眩晕";
            else if(b.armor>0)status=QString("岩石护甲   %1s").arg(b.armorTime,0,'f',1);
            else if(b.grid>0)status="电磁干扰  ·  转台躲避";
            else if(b.flash>0)status=Chiefs::skills[b.skill]+"  ·  已释放";
            p.save();p.translate(sceneRect().center().x(),3+row*46);
            Art::round(p,{-260,0,520,42},18,QColor(50,27,53,239),tone,2);
            Art::star(p,{-238,20},10,tone);
            Art::label(p,{-226,0,98,40},b.elite?QString("魔影副将"):Chiefs::names[b.stage],b.elite?17:20,tone,800);
            auto meter=[&](double ratio,double y,QColor color){
                Art::round(p,{-120,y,158,9},4,QColor("#150e27"));
                if(ratio>0)Art::round(p,{-120,y,158*qMin(1.,ratio),9},4,color);
            };
            meter(e.health/e.maxHealth,9,QColor("#ff696a"));
            meter(b.armor>0?b.armor/(.12*e.maxHealth):b.cast>0 || b.stun>0?b.damage/(.08*e.maxHealth):0,23,b.armor>0?QColor("#ffcf61"):QColor("#5bf5ea"));
            Art::label(p,{43,1,210,39},status,16,Qt::white,700);
            p.restore();
            ++row;
        }
    }

