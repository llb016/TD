#pragma once
#include "cannon.h"
#include <QToolButton>
#include <QSet>
static const QVector<TowerType> stock={
    {"bottle","普通塔",":/towers/bottle-1.png",70},
    {"sun","太阳",":/towers/sun-1.png",120},
    {"fan","风扇",":/towers/fan-1.png",110},
    {"moon","月亮",":/towers/moon-1.png",130},
    {"bomb","大炮",":/garden/cannon",140}
};
static constexpr int cannonLimit=3;
static int cannonCount(const Frame& f){
    return int(std::count_if(f.towers.cbegin(),f.towers.cend(),[](const Tower& t){return t.type=="bomb";}));
}
static double reach(const Tower& t){
    return (t.type=="sun"?2.2:t.type=="bomb"?3.65:t.type=="moon"?2.75:3.1)+.32*(t.level-1);
}
static QPixmap towerImage(const TowerType& t){
    static QHash<QString,QPixmap> cache;
    if(!cache.contains(t.id))cache[t.id]=t.id=="bomb"?gardenCannon(1):Art::towerSprite(t.icon);
    return cache.value(t.id);
}
static bool selectKit(QWidget* parent,QString name,QVector<TowerType>& kit){
    QDialog dialog(parent);
    dialog.setWindowTitle("出战配置");
    dialog.setStyleSheet(R"(
        QDialog{background:#fff2cc;}
        QLabel{color:#774223;background:transparent;font:bold 17px 'Microsoft YaHei UI';}
        QToolButton{color:#784622;background:#fffbe9;border:3px solid #e0ba78;border-bottom:6px solid #d29651;border-radius:20px;font:bold 16px 'Microsoft YaHei UI';}
        QToolButton:hover{background:#fff6ad;}
        QToolButton:checked{color:#24593b;background:#dbf6ad;border-color:#71ac45;border-bottom-color:#4e8836;}
        QPushButton{font:bold 18px 'Microsoft YaHei UI';color:#653511;background:#ffcf57;border:2px solid #d6892d;border-bottom:5px solid #ba722e;border-radius:16px;padding:10px 28px;}
        QPushButton:hover{background:#ffe480;} QPushButton:disabled{background:#d5cdbc;color:#847a69;})");
    auto layout=new QVBoxLayout(&dialog);
    layout->setContentsMargins(25,23,25,25);layout->setSpacing(17);
    auto title=new QLabel(name+"  ·  出战配置");
    title->setStyleSheet("font:bold 27px 'Microsoft YaHei UI';");
    layout->addWidget(title,0,Qt::AlignCenter);
    auto hint=new QLabel("选择 1 至 3 种炮台，点击已选卡片可取消");
    layout->addWidget(hint,0,Qt::AlignCenter);
    auto cards=new QHBoxLayout;layout->addLayout(cards);
    const QStringList traits={"快速单攻","环形灼烧","直线穿透","弹射减速","爆炸 · 限3座"};
    QVector<QToolButton*> buttons;
    for(int i=0;i<stock.size();i++){
        auto t=stock[i];
        auto b=new QToolButton;
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        auto pic=towerImage(t);QPixmap tile(92,92);tile.fill(Qt::transparent);
        QPainter painter(&tile);auto small=pic.scaled(86,86,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        painter.drawPixmap((92-small.width())/2,(92-small.height())/2,small);painter.end();
        b->setIcon(QIcon(tile));b->setIconSize({88,88});
        b->setText(t.name+"\n"+traits[i]+"\n"+QString::number(t.buildCost)+" 金币");
        b->setCheckable(true);b->setFixedSize(146,212);
        for(auto chosen:kit)if(t.id==chosen.id)b->setChecked(true);
        buttons<<b;cards->addWidget(b);
    }
    auto row=new QHBoxLayout;layout->addLayout(row);
    auto back=new QPushButton("返回");auto go=new QPushButton;
    row->addWidget(back);row->addStretch();row->addWidget(go);
    auto update=[&]{
        int n=0;for(auto b:buttons)n+=b->isChecked();
        go->setEnabled(n>0);go->setText(QString("保存配置    %1 / 3").arg(n));
        return n;
    };
    for(auto b:buttons)QObject::connect(b,&QToolButton::clicked,&dialog,[&,b]{
        if(update()>3){b->setChecked(false);update();hint->setText("已选满三种，请先取消一张绿色卡片");}
        else hint->setText("选择 1 至 3 种炮台，点击已选卡片可取消");
    });
    QObject::connect(go,&QPushButton::clicked,&dialog,&QDialog::accept);
    QObject::connect(back,&QPushButton::clicked,&dialog,&QDialog::reject);
    update();
    if(dialog.exec()!=QDialog::Accepted)return false;
    kit.clear();for(int i=0;i<buttons.size();i++)if(buttons[i]->isChecked())kit<<stock[i];
    return true;
}

