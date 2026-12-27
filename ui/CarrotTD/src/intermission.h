#pragma once
#include <QButtonGroup>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QPainter>
#include <QResizeEvent>

class GardenAction final:public QPushButton{
public:
    int mode;
    GardenAction(QString title,int id,QWidget* owner):QPushButton(title,owner),mode(id){
        setCursor(Qt::PointingHandCursor);setAccessibleName(title);setToolTip(title);
    }
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        if(mode<2){
            p.scale(width()/48.,height()/48.);p.translate(24,isDown()?25:24);
            p.setPen(Qt::NoPen);p.setBrush(QColor(74,42,24,90));p.drawEllipse(QPointF(0,2),22,22);
            QLinearGradient g(0,-22,0,22);g.setColorAt(0,QColor("#fff8cd"));g.setColorAt(.6,QColor("#ffd574"));g.setColorAt(1,QColor("#e69a37"));
            p.setPen(QPen(QColor("#a96234"),2));p.setBrush(g);p.drawEllipse(QPointF(),21,21);
            p.setPen(QPen(QColor("#fff3c4"),1.5));p.drawArc(QRectF(-17,-17,34,34),55*16,83*16);
            double s=underMouse()?1.1:1;p.scale(s,s);
            if(!mode){p.scale(.69,.69);Art::monster(p,{0,7},MonsterKind::Runner,.2,false);}
            else p.drawPixmap(QRectF(-15,-15,30,30),towerImage(stock[1]),towerImage(stock[1]).rect());
            return;
        }
        p.scale(width()/231.,height()/72.);p.translate(0,isDown()?4:underMouse()?-1:1);
        bool teal=mode==2;
        Art::round(p,{5,9,221,58},27,QColor("#874427"),QColor("#6a391e"),2);
        QLinearGradient g(0,3,0,60);
        g.setColorAt(0,teal?QColor("#95f3d8"):QColor("#fff2a9"));
        g.setColorAt(.52,teal?QColor("#54c9ae"):QColor("#ffcf56"));
        g.setColorAt(1,teal?QColor("#219b8e"):QColor("#ed8b26"));
        p.setPen(QPen(QColor("#8e5024"),2));p.setBrush(g);p.drawRoundedRect(QRectF(5,3,221,59),27,27);
        p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor(255,250,207,210),2));p.drawRoundedRect(QRectF(9,7,213,51),23,23);
        if(underMouse()){p.setPen(Qt::NoPen);p.setBrush(QColor(255,255,255,40));p.drawRoundedRect(QRectF(7,4,217,55),26,26);}
        p.setBrush(QColor("#fff7d0"));p.setPen(QPen(QColor("#995428"),2));p.drawEllipse(QPointF(39,32),23,23);
        if(teal)p.drawPixmap(QRectF(21,14,36,36),towerImage(stock[2]),towerImage(stock[2]).rect());
        else{
            p.setBrush(QColor("#53b69c"));p.drawPolygon(QPolygonF{{22,25},{33,19},{45,24},{55,19},{55,40},{45,45},{33,40},{22,45}});
            p.setPen(QPen(QColor("#ffefbc"),2));p.drawLine(33,21,33,39);p.drawLine(45,25,45,43);
            Art::star(p,{41,31},10,QColor("#ffca36"));
        }
        Art::label(p,{57,13,136,42},text(),24,teal?QColor("#124d49"):QColor("#78360b"),800);
        p.setPen(QPen(teal?QColor("#216658"):QColor("#93451d"),4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{194,26},{200,32},{194,38}});
    }
};

class RewardCard final:public QPushButton {
public:
    int perk=0;
    QString title,amount;
    RewardCard(QWidget* parent):QPushButton(parent){
        setCheckable(true);setCursor(Qt::PointingHandCursor);
    }
    void configure(int k,QString name,QString value){
        perk=k;title=name;amount=value;setAccessibleName(name+value);update();
    }
    void emblem(QPainter& p){
        p.save();p.translate(142,81);
        QColor ink("#8a4d24"),gold("#ffbf32");
        auto coin=[&](int x,int y,double r){
            p.setPen(QPen(ink,2));p.setBrush(QColor("#dd8126"));p.drawEllipse(QPointF(x,y+3),r,r);
            p.setBrush(gold);p.drawEllipse(QPointF(x,y),r,r);p.setPen(QPen(QColor("#ffe679"),2));p.drawEllipse(QPointF(x,y),r-4,r-4);
            Art::star(p,{double(x),double(y)},r*.56,QColor("#fff6bc"));
        };
        if(perk<2){
            auto icon=towerImage(stock[perk?2:4]);
            p.drawPixmap(QRectF(-34,-34,68,68),icon,icon.rect());
            if(perk)for(int i=0;i<3;i++){p.setPen(QPen(QColor("#fffce3"),3));p.drawArc(QRectF(-38,-38,76,76),i*1920,930);}
        }else if(perk==2){coin(-15,-2,20);coin(11,-10,24);coin(1,12,25);}
        else if(perk==3){
            p.setPen(QPen(ink,3));p.setBrush(gold);
            p.drawPolygon(QPolygonF{{0,-37},{33,-23},{28,12},{18,27},{0,38},{-18,27},{-28,12},{-33,-23}});
            p.scale(.8,.8);p.setBrush(QColor("#369cbf"));p.setPen(QPen(QColor("#fff5bf"),3));
            p.drawPolygon(QPolygonF{{0,-37},{33,-23},{28,12},{18,27},{0,38},{-18,27},{-28,12},{-33,-23}});
            Art::star(p,{0,-3},20,QColor("#fff4a2"));
        }else if(perk==4){
            p.scale(1.4,1.4);Art::monster(p,{-4,6},MonsterKind::Normal,0,false);coin(11,11,13);
        }else{
            Art::round(p,{-31,-18,62,46},8,QColor("#a95a2d"),ink,3);
            Art::round(p,{-34,-26,68,24},7,QColor("#ed9541"),ink,3);
            Art::round(p,{-24,-24,8,49},3,gold);Art::round(p,{16,-24,8,49},3,gold);coin(0,2,15);
        }
        p.restore();
    }
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        p.scale(width()/284.,height()/238.);
        p.translate(0,isDown()?4:(underMouse()||isChecked()?-4:0));
        QColor accent=QColor(QStringList{"#d15a2b","#178977","#c17b19","#287cb0","#a85584","#987039"}[perk]);
        Art::round(p,{7,15,270,216},26,QColor(60,36,20,100));
        QLinearGradient paper(0,7,0,222);paper.setColorAt(0,QColor("#fffef1"));paper.setColorAt(1,isChecked()?QColor("#dcf7cd"):QColor("#ffedbb"));
        p.setBrush(paper);p.setPen(QPen(isChecked()?QColor("#26976b"):QColor("#c98435"),4));
        p.drawRoundedRect(QRectF(7,9,270,214),25,25);
        p.setPen(QPen(QColor("#fff9da"),2));p.setBrush(Qt::NoBrush);p.drawRoundedRect(QRectF(13,15,258,201),19,19);
        QRadialGradient aura(142,81,93);aura.setColorAt(0,accent.lighter(155));aura.setColorAt(1,QColor(255,254,212,0));
        p.setPen(Qt::NoPen);p.setBrush(aura);p.drawEllipse(QPointF(142,81),100,64);
        p.setBrush(accent.lighter(170));p.setPen(QPen(accent,2));p.drawEllipse(QPointF(142,81),43,43);
        Art::star(p,{74,58},9,QColor("#ffbe35"));Art::star(p,{205,99},7,QColor("#ffbf36"));
        emblem(p);
        Art::label(p,{12,127,260,36},title,24,QColor("#6c3719"),800);
        Art::round(p,{39,169,206,36},18,QColor(255,255,255,185));
        Art::label(p,{35,167,214,38},amount,18,accent.darker(120),700);
        if(isChecked()){
            p.setPen(Qt::NoPen);p.setBrush(QColor("#218a60"));p.drawEllipse(QPointF(249,38),16,16);
            p.setPen(QPen(Qt::white,3.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.drawPolyline(QPolygonF{{241,38},{247,44},{257,32}});
        }
    }
};

class CampPage final:public QWidget {
    QPixmap landscape{":/menu/levels.png"};

    QButtonGroup* group=new QButtonGroup(this);
    QGraphicsOpacityEffect* opacity=new QGraphicsOpacityEffect(this);
    QPropertyAnimation* reveal=new QPropertyAnimation(opacity,"opacity",this);
    QVector<QPair<QWidget*,QRectF>> items;
    QString stage,stats;
    int selectedCount=0;
    void bind(QWidget* w,QRectF r){items.append({w,r});}
    void place(){
        double z=qMin(width()/1100.,height()/650.);
        for(auto& it:items){
            auto r=it.second;
            it.first->setGeometry(QRectF((width()-1100*z)*.5+r.x()*z,(height()-650*z)*.5+r.y()*z,r.width()*z,r.height()*z).toAlignedRect());
        }
    }
public:
    QVector<RewardCard*> cards;
    QVector<QPushButton*> picks;
    QPushButton* depart=new QPushButton("选好增益后出发",this);
    CampPage(){
        setGraphicsEffect(opacity);reveal->setDuration(350);reveal->setStartValue(0.);reveal->setEndValue(1.);
        for(int i=0;i<3;i++){
            auto card=new RewardCard(this);group->addButton(card,i);cards<<card;
            bind(card,{106.+302*i,140,284,238});
            connect(card,&QPushButton::clicked,this,[this]{refresh();});
        }
        for(int i=0;i<stock.size();i++){
            auto b=new QPushButton(stock[i].name,this);picks<<b;
            b->setAccessibleName(stock[i].name);b->setToolTip(QString("%1 · %2 金币").arg(stock[i].name).arg(stock[i].buildCost));
            b->setCursor(Qt::PointingHandCursor);b->setCheckable(true);b->setIcon(QIcon(towerImage(stock[i])));b->setIconSize({38,38});
            b->setStyleSheet("QPushButton{background:#fff9e3;color:#7b4c28;font:bold 16px 'Microsoft YaHei UI';border:2px solid #dcbb84;border-radius:15px;padding:0px;}QPushButton:checked{background:#d5f4c4;border:3px solid #349869;color:#165a3d;}QPushButton:hover{background:#ffedac;}");
            bind(b,{148.+163*i,445,152,64});
            connect(b,&QPushButton::clicked,this,[this,b]{
                if(std::count_if(picks.begin(),picks.end(),[](auto a){return a->isChecked();})>3)b->setChecked(false);
                refresh();
            });
        }
        bind(depart,{406,543,288,66});depart->setCursor(Qt::PointingHandCursor);
        depart->setStyleSheet("QPushButton{font:bold 21px 'Microsoft YaHei UI';color:#783408;border:2px solid #9e571c;border-bottom:6px solid #914618;border-radius:28px;background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #fff59f,stop:0.55 #ffcb36,stop:1 #ffa111);padding:0px;}QPushButton:hover{background:#ffe272;}QPushButton:disabled{background:#e5d4ac;color:#836d4c;border-color:#ac8658;}");
    }
    void refresh(){
        selectedCount=0;for(auto b:picks)selectedCount+=b->isChecked();
        depart->setEnabled(selectedCount>0 && group->checkedId()>=0);
        depart->setText(!selectedCount?"请至少选一种炮台":group->checkedId()<0?"请先选择增益":"前往"+stage+"   ›");
        update();
    }
    int selection() const{return group->checkedId();}
    QVector<TowerType> loadout() const{
        QVector<TowerType> result;for(int i=0;i<picks.size();i++)if(picks[i]->isChecked())result<<stock[i];return result;
    }
    void setup(const QVector<TowerType>& kit,QString name,QString progress){
        stage=name;stats=progress;
        group->setExclusive(false);for(auto c:cards)c->setChecked(false);group->setExclusive(true);
        for(int i=0;i<picks.size();i++)picks[i]->setChecked(std::any_of(kit.begin(),kit.end(),[i](auto t){return t.id==stock[i].id;}));
        place();refresh();reveal->stop();reveal->start();
    }
    void resizeEvent(QResizeEvent*) override{place();}
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        auto size=landscape.size().scaled(this->size(),Qt::KeepAspectRatioByExpanding);
        p.drawPixmap(QRect((width()-size.width())/2,(height()-size.height())/2,size.width(),size.height()),landscape);
        p.fillRect(rect(),QColor(12,57,48,89));
        double z=qMin(width()/1100.,height()/650.);p.translate((width()-1100*z)*.5,(height()-650*z)*.5);p.scale(z,z);
        Art::round(p,{170,74,760,67},32,QColor(44,67,45,220),QColor("#ebc06a"),2);
        Art::label(p,{180,94,740,39},stats,18,QColor("#fff4c8"),700);
        Art::round(p,{384,30,332,65},29,QColor("#874621"));
        QLinearGradient wood(0,21,0,90);wood.setColorAt(0,QColor("#f4b458"));wood.setColorAt(1,QColor("#b86523"));
        p.setBrush(wood);p.setPen(QPen(QColor("#81451c"),3));p.drawRoundedRect(QRectF(384,22,332,65),28,28);
        Art::label(p,{385,23,330,65},"选择旅途增益",31,QColor("#fff6ce"),800);
        for(int x:{417,683})Art::star(p,{double(x),54},12,QColor("#ffec80"));
        Art::round(p,{117,394,866,140},23,QColor(79,47,20,142));
        Art::round(p,{117,387,866,140},23,QColor("#ffedc5"),QColor("#ae702e"),3);
        Art::label(p,{148,395,252,44},QString("下关炮台    %1 / 3").arg(selectedCount),21,QColor("#6d391d"),800,Qt::AlignVCenter|Qt::AlignLeft);
        Art::label(p,{377,395,565,44},selectedCount==3?"已选满，点击绿色炮台可取消选择":"点击调整搭配，最多携带三种炮台",16,QColor("#90572c"),500,Qt::AlignRight|Qt::AlignVCenter);
    }
};

