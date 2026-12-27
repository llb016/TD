#pragma once
#include "boss_art.h"
#include <QStackedWidget>
#include <QGridLayout>
static QString runName(int n){
    return QStringList{"溪谷折径","春芽秘径","双翼回廊","云顶折桥"}.value(n-1);
}
static QPixmap portrait(int i){
    QPixmap pix(176,150);pix.fill(Qt::transparent);
    QPainter p(&pix);p.setRenderHint(QPainter::Antialiasing);p.translate(88,93);const double scale=i==5?2.02:2.45;p.scale(scale,scale);
    Art::monster(p,{},MonsterKind(i),0,false);return pix;
}
static QString almanacStyle(){
    return R"(
    QDialog{background:#fff1ca;}
    QLabel{background:transparent;color:#71411c;font:16px 'Microsoft YaHei UI';}
    QLabel#bookTitle{font:bold 28px 'Microsoft YaHei UI';}
    QLabel#entryTitle{font:bold 19px 'Microsoft YaHei UI';color:#236553;}
    QFrame#entry{background:#fffbeb;border:2px solid #e4b765;border-radius:17px;}
    QPushButton{font:bold 17px 'Microsoft YaHei UI';color:#663514;background:#ffd160;border:2px solid #cd8030;border-bottom:5px solid #af672d;border-radius:16px;padding:9px 21px;}
    QPushButton:hover{background:#ffe9a3;}
    QPushButton:pressed{background:#ffb940;}
    )";
}
static void handbook(QWidget* parent,bool enemies){
    QDialog d(parent);d.setStyleSheet(almanacStyle());
    d.setWindowTitle(enemies?"怪物图鉴":"炮台图鉴");
    auto v=new QVBoxLayout(&d);v->setContentsMargins(22,18,22,18);v->setSpacing(14);
    auto h=new QLabel(d.windowTitle());h->setObjectName("bookTitle");v->addWidget(h,0,Qt::AlignCenter);
    auto pages=new QStackedWidget;v->addWidget(pages);
    auto index=new QWidget;pages->addWidget(index);
    auto grid=new QGridLayout(index);grid->setContentsMargins(0,0,0,0);grid->setSpacing(11);
    QStringList detail=enemies?QStringList{
        "沿路前进，没有特殊技能。","速度为普通怪的 1.55 倍，适合用月亮拦截。",
        "阵亡后使附近炮台攻速降低 3.5 秒。","生命为普通怪的 2.5 倍。漏掉会扣 2 点生命。",
        "阵亡时分成两只幼崽，幼崽沿原路继续前进。","最后一波出现，漏过扣 6 点。点击下方查看首领技能。"}:
        QStringList{"快速单体攻击，适合补漏。","向四周释放光圈，命中的目标均受伤。",
        "扇叶沿直线穿透多个目标，适合守长直路。","月牙可在两只怪之间弹射，命中后减速 1.6 秒。","爆炸半径 1.4 格，每张地图最多同时放 3 座。"};
    for(int i=0;i<detail.size();i++){
        auto card=new QFrame;card->setObjectName("entry");card->setFixedSize(249,194);
        auto l=new QVBoxLayout(card);l->setContentsMargins(14,8,14,9);l->setSpacing(2);
        auto icon=new QLabel;icon->setPixmap((enemies?portrait(i):towerImage(stock[i])).scaled(91,76,Qt::KeepAspectRatio,Qt::SmoothTransformation));
        l->addWidget(icon,0,Qt::AlignCenter);
        auto name=new QLabel(enemies?QString::fromUtf8(monsterSpecs[i].name):stock[i].name+QString("   %1 金币").arg(stock[i].buildCost));
        name->setObjectName("entryTitle");l->addWidget(name,0,Qt::AlignCenter);
        auto body=new QLabel(detail[i]);body->setWordWrap(true);body->setAlignment(Qt::AlignCenter);
        body->setMinimumHeight(54);l->addWidget(body);
        grid->addWidget(card,i/3,i%3);
    }
    if(!enemies){
        auto help=new QLabel("布防提示\n\n在首页「出战配置」中选择最多三种炮台。点击已建炮台可升级或出售。");
        help->setStyleSheet("color:#486b37;background:#e7f4c9;border-radius:17px;padding:18px;font:bold 16px 'Microsoft YaHei UI';");
        help->setFixedSize(249,194);help->setWordWrap(true);help->setAlignment(Qt::AlignCenter);grid->addWidget(help,1,2);
    }
    auto footer=new QHBoxLayout;footer->addStretch();v->addLayout(footer);
    if(enemies){
        auto guide=new QWidget;pages->addWidget(guide);
        auto row=new QVBoxLayout(guide);row->setContentsMargins(0,0,0,0);row->setSpacing(10);
        auto intro=new QLabel("生命降至 65% 时蓄力。点击首领集火，2.5 秒内打掉最大生命的 8%，打断并眩晕 1 秒。");
        intro->setWordWrap(true);intro->setFixedWidth(769);
        intro->setStyleSheet("background:#49335b;color:#fff3c3;font:bold 16px 'Microsoft YaHei UI';padding:9px 18px;border-radius:14px;");
        row->addWidget(intro);
        auto cards=new QGridLayout;cards->setSpacing(10);row->addLayout(cards);
        const QStringList notes={"获得 12% 最大生命的护甲，持续 4 秒。集火破甲或等护甲消散。",
            "入口召来两只疾跑怪，间隔 0.6 秒，无击杀金币。守住汇合点。",
            "区域攻速降低 40%，持续 4 秒。转台躲避。空台改用岩甲。",
            "震停最近两座塔 2 秒。分散主力，留后排补漏。红色坍塌预警期间推迟蓄力。"};
        for(int i=1;i<=4;i++){
            auto card=new QFrame;card->setObjectName("entry");card->setFixedSize(379,154);
            auto line=new QHBoxLayout(card);line->setContentsMargins(9,6,11,6);
            QPixmap icon(100,100);icon.fill(Qt::transparent);
            {QPainter p(&icon);p.setRenderHint(QPainter::Antialiasing);p.translate(50,63);Chiefs::body(p,i,0,false);}
            auto face=new QLabel;face->setPixmap(icon);line->addWidget(face);
            auto info=new QVBoxLayout;info->setSpacing(2);line->addLayout(info);
            auto region=new QLabel(QString("0%1   %2").arg(i).arg(runName(i)));
            region->setStyleSheet("color:#92613d;font:bold 14px 'Microsoft YaHei UI';");info->addWidget(region);
            auto name=new QLabel(Chiefs::names[i]+" · "+Chiefs::skills[i]);name->setObjectName("entryTitle");info->addWidget(name);
            auto note=new QLabel(notes[i-1]);note->setWordWrap(true);info->addWidget(note);
            cards->addWidget(card,(i-1)/2,(i-1)%2);
        }
        auto tab=new QPushButton("首领技能  →");tab->setObjectName("chiefTab");footer->addWidget(tab);
        QObject::connect(tab,&QPushButton::clicked,&d,[=]{
            bool boss=pages->currentIndex()==0;pages->setCurrentIndex(boss?1:0);
            h->setText(boss?"首领图鉴":"怪物图鉴");tab->setText(boss?"←  普通怪物":"首领技能  →");
        });
    }
    auto done=new QPushButton("返回首页");footer->addWidget(done);footer->addStretch();
    QObject::connect(done,&QPushButton::clicked,&d,&QDialog::accept);
    d.exec();
}

