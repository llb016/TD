    #include "cloud_paint.inl"
    #include "boss_paint.inl"
    void drawCampaign(QPainter& p,QRectF visible){
        p.save();
        const bool textured=terrainFor(map)!=SpringArt::Terrain::Meadow;
        if(map.platforms && !sceneRect().contains(visible))SpringArt::water(p,visible,sceneRect().height());
        else p.fillRect(visible,QColor("#86b544"));
        for(const auto& b:frame.bosses)if(b.skill==4 && b.flash>.68){
            double u=(1-b.flash)/.32;
            p.translate(2*(1-u)*sin(41*u),3*(1-u)*sin(32*u));
            break;
        }
        p.drawPixmap(0,0,gardenBoard);
        const double unit=gridTransform(map).m11(),now=frame.clock;
        auto glow=[&](QPointF c,QColor tint,double r,int alpha){
            QRadialGradient g(c,r);tint.setAlpha(alpha);g.setColorAt(0,tint);
            tint.setAlpha(0);g.setColorAt(1,tint);p.setBrush(g);p.setPen(Qt::NoPen);p.drawEllipse(c,r,r);
        };
        auto bar=[&](QPointF c,double ratio,double w){
            Art::round(p,{c.x()-w/2-1,c.y()-1,w+2,7},3,QColor("#523525"));
            Art::round(p,{c.x()-w/2,c.y(),w*qBound(0.,ratio,1.),5},2,ratio>.3?QColor("#8af562"):QColor("#ff634c"));
        };
        if(map.cloud)cloudDetails(p);
        for(auto s:map.spawns)SpringArt::gate(p,screenPosition(s),-1,textured);
        for(auto portal:map.portals){
            auto c=screenPosition(portal.cell);
            SpringArt::gate(p,c,portal.pair,textured);
            c.ry()-=textured?15:8;
            QColor color(portal.pair?"#c087ff":"#37ffed");
            glow(c,color,35+4*sin(5*now),175);
            p.save();p.translate(c);p.scale(.89,1.05);p.rotate((portal.exit?-1:1)*now*106);
            for(int i=0;i<3;i++){
                p.rotate(120);p.setPen(QPen(color.lighter(140),2,Qt::SolidLine,Qt::RoundCap));
                p.drawArc(QRectF(-17,-17,34,34),0,73*16);
                Art::star(p,{21,0},3.6,QColor("#ffffde"));
                p.setPen(QPen(color,2));p.drawArc(QRectF(-11,-11,22,22),44*16,79*16);
            }
            p.restore();
        }
        for(int i=0;i<map.barriers.size();++i)Art::barrier(p,screenPosition(map.barriers[i]),frame.gatesOpen.value(i));
        if(map.platforms){drawPlatforms(p);SpringArt::pivot(p,screenPosition(map.goal));}
        SpringArt::goal(p,screenPosition(map.goal));
        for(auto& o:frame.obstacles){
            auto c=screenPosition(o.cell+QPointF(.5,.5)*(o.size-1));
            SpringArt::obstacle(p,c,o.kind,o.size);
            if(o.health<o.maxHealth)bar(c-QPointF(0,o.size*40),double(o.health)/o.maxHealth,42);
        }
        if(selected){
            auto c=screenPosition(*selected);
            p.setPen(QPen(QColor("#fff3bb"),3));p.setBrush(QColor(240,210,48,90));
            p.drawRoundedRect(QRectF(c-QPointF(26,26),QSizeF(52,52)),11,11);
            for(auto& t:frame.towers)if(t.cell==*selected){
                double r=unit*reach(t);
                p.setBrush(QColor(14,163,220,38));p.setPen(QPen(QColor("#1f90bd"),2,Qt::DashLine));
                p.drawEllipse(c,r,r);
            }
        }
        bossField(p);
        for(auto& t:frame.towers){
            auto c=map.platforms && map.platforms->contains(t.cell,frame.platformsFlipped)?platformPosition(t.cell):screenPosition(t.cell);
            double pulse=sin(t.kick/.19*3.14159);
            p.save();p.translate(c);
            SpringArt::tower(p,{},t.type,towerIcons.value(t.type),t.level,t.bearing,pulse);
            p.restore();
            if(t.disabled>0){
                glow(c,QColor("#ab4aff"),43,210);
                Art::round(p,{c.x()-25,c.y()-15,50,30},11,QColor("#542166"),QColor("#ffb9ff"),2);
                Art::label(p,{c.x()-25,c.y()-15,50,30},QString("Ⅱ%1").arg(t.disabled,0,'f',1),15,Qt::white,800);
            }else if(t.frost>0){
                glow(c,QColor("#62e6ff"),42,180);
                p.setPen(QPen(QColor("#e2ffff"),2.8));p.setBrush(Qt::NoBrush);p.drawEllipse(c,26,26);
                Art::label(p,{c.x()-25,c.y()-48,50,19},QString("冰 %1").arg(qCeil(t.frost)),14,QColor("#174c90"),800);
            }
        }
        for(auto& e:frame.enemies){
            auto c=screenPosition(e.position);
            double phase=e.stride;
            double scale=1-e.warp/.355;
            for(auto gate:map.portals)if(!gate.exit)scale=qMin(scale,.17+QLineF(gate.cell,e.position).length()*1.33);
            if(e.slow>0)glow(c,QColor("#82edff"),35,205);
            p.save();p.translate(c);p.scale(scale,scale);p.rotate(e.lean*4+2.2*sin(phase)+e.warp*270);
            double hit=e.hurt/.16;
            p.scale(1+.14*hit+.026*sin(phase),1-.2*hit-.026*sin(phase));
            if(e.kind==MonsterKind::Boss){if(const auto* bs=frame.bossFor(e))Chiefs::body(p,bs->stage,phase*.1,e.left);}
            else Art::monster(p,{},e.kind,phase*.1,e.left);
            if(hit>0)glow({0,-7},QColor("#fff6c2"),30,int(242*hit));
            p.restore();
            if(e.kind==MonsterKind::Boss && frame.bossFor(e))bossAura(p,e);
            if(scale>.7)bar(c-QPointF(0,45*monsterSpec(e.kind).scale),e.health/e.maxHealth,e.kind==MonsterKind::Boss?72:38);
        }
        for(auto& s:frame.effects){
            double u=s.age/s.life;
            auto c=screenPosition(s.b);
            if(s.type=="defeat" || s.type=="arrival" || s.type=="quake" || s.type=="shock" ||
               s.type=="sprout" || s.type=="interrupt" || s.type=="shards" || s.type=="plating"){
                bossFx(p,s,c,u);continue;
            }
            QColor color(s.type=="aqua"?"#51eafa":s.type=="violet"||s.type=="moon"?"#be7cff":
                s.type=="fan"?"#46edae":s.type=="blast"||s.type=="bomb"?"#ff7338":s.type=="bottle"?"#70cfff":"#ffca32");
            p.save();p.setOpacity(1-u);
            if(s.type=="sun"){
                double r=s.radius*unit*(.09+.91*u);
                QRadialGradient field(c,r);
                field.setColorAt(0,QColor(255,168,0,0));field.setColorAt(.74,QColor(255,170,0,24));
                field.setColorAt(.96,QColor(255,217,35,170));field.setColorAt(1,QColor(255,255,208,240));
                p.setBrush(field);p.setPen(QPen(QColor("#ff9c12"),6));p.drawEllipse(c,r,r);
                p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#fffbe0"),3));p.drawEllipse(c,r-2,r-2);
                p.translate(c);p.rotate(u*40);
                for(int i=0;i<18;i++){
                    p.rotate(20);p.drawLine(QPointF(r+5,0),QPointF(r+11,0));
                }
            }else if(s.type=="hit" || (s.type=="aqua" && s.radius<.4)){
                p.translate(c-QPointF(0,6));p.rotate(25*u);
                glow({},color,26,200);
                Art::star(p,{},18*(1-u),QColor("#fffce1"));
                for(int j=0;j<7;++j){
                    p.rotate(360./7);double r=6+u*(j%2?20:30);
                    p.setPen(QPen(j%2?color:QColor("#fffdf2"),3.5,Qt::SolidLine,Qt::RoundCap));
                    p.drawLine(QPointF(r,0),QPointF(r+9*(1-u),0));
                }
            }else if(s.radius>0){
                if(s.type=="blast"){
                    glow(c,QColor("#ff5d13"),86,205);
                    p.setPen(Qt::NoPen);
                    for(int i=0;i<8;i++){
                        double a=i*.7854,r=16+42*u;
                        p.setBrush(u<.52?QColor(255,170,30,185):QColor(103,73,89,114));
                        double size=(1-u)*23;
                        p.drawEllipse(c+QPointF(cos(a)*r,sin(a)*r-u*15),size,size);
                    }
                    Art::star(p,c,48*(1-u),QColor("#fff8a7"));
                }
                double r=s.radius*unit*(1-(1-u)*(1-u));
                glow(c,color,qMax(1.,r*1.25),160);
                p.setBrush(Qt::NoBrush);p.setPen(QPen(color,5*(1-u)+.2));p.drawEllipse(c,r,r);
                p.setPen(QPen(QColor("#fff6d3"),1.6));p.drawEllipse(c,.89*r,.89*r);
                p.translate(c);p.rotate(40*u);
                for(int j=0;j<9;++j){
                    p.rotate(40);Art::star(p,{r*(j%2?.8:1.05),0},(1-u)*(s.radius>1?8:5),j%2?color:QColor("#fffed6"));
                }
            }else{
                auto a=screenPosition(s.a);
                p.setPen(QPen(color,10*(1-u)+1,Qt::SolidLine,Qt::RoundCap));p.drawLine(a,c);
                p.setPen(QPen(QColor("#ffffe2"),4*(1-u)+.5,Qt::SolidLine,Qt::RoundCap));p.drawLine(a,c);
            }
            p.restore();
        }
        for(auto& m:frame.missiles){
            const auto c=screenPosition(m.b);
            p.save();p.translate(c);
            if(m.type=="fan"){
                glow({},QColor("#6bfff0"),26,190);
                p.rotate(m.age*840);
                QPainterPath blade;
                blade.moveTo(0,0);blade.cubicTo(3,-17,10,-21,16,-13);
                blade.cubicTo(20,-5,11,1,0,0);
                for(int i=0;i<3;++i){
                    p.rotate(120);p.setPen(QPen(QColor("#126960"),1.6));
                    p.setBrush(QColor("#54f1ac"));p.drawPath(blade);
                    p.setPen(QPen(QColor("#dffff4"),2));p.drawArc(QRectF(-20,-20,40,40),0,58*16);
                }
                p.setBrush(QColor("#ffdb37"));p.drawEllipse(QPointF(),5,5);
            }else if(m.type=="moon"){
                glow({},QColor("#a75fff"),29,224);
                p.rotate(-QLineF(screenPosition(m.a),c).angle()+18*sin(m.age*11));
                QPainterPath moon;
                moon.moveTo(-9,-17);moon.cubicTo(20,-16,20,16,-9,17);
                moon.cubicTo(6,10,6,-10,-9,-17);
                p.setBrush(QColor("#ffec70"));p.setPen(QPen(QColor("#854894"),2));p.drawPath(moon);
                Art::star(p,{-5,-2},5,QColor("#fffde2"));
            }else if(m.type=="bomb"){
                p.setPen(Qt::NoPen);p.setBrush(QColor(51,28,25,90));
                p.drawEllipse(QPointF(0,m.radius*gridTransform(map).m22()),10.,4.);
                p.rotate(300*m.age);
                p.setPen(QPen(QColor("#683422"),4));p.drawLine(0,-9,5,-17);
                Art::star(p,{5,-17},7+2*sin(48*m.age),QColor("#ff9529"));
                QRadialGradient metal(-4,-6,18);
                metal.setColorAt(0,QColor("#cfd7ff"));metal.setColorAt(.38,QColor("#575374"));metal.setColorAt(1,QColor("#241832"));
                p.setBrush(metal);p.setPen(QPen(QColor("#ffa63a"),2));p.drawEllipse(QPointF(),11,11);
            }else{
                glow({},QColor("#73edff"),17,220);
                p.rotate(-QLineF(screenPosition(m.a),c).angle());
                Art::round(p,{-10,-5,19,10},5,QColor("#ffcb37"),QColor("#88451e"),1.7);
                Art::round(p,{-6,-3,11,3},1.5,QColor("#fffde0"));
            }
            p.restore();
        }
        for(auto& f:frame.faults)if(!f.down && f.label){
            auto c=screenPosition(f.cell);
            Art::round(p,{c.x()-19,c.y()-33,38,22},9,QColor("#c83417"),QColor("#fff4af"),1.5);
            Art::label(p,{c.x()-19,c.y()-33,38,22},QString("! %1").arg(qCeil(f.breakAt-now)),15,Qt::white,800);
        }
        if(!frame.bosses.isEmpty())bossPanel(p);
        p.restore();
    }

