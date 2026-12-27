int Campaign::test(){
    auto mouse=[&](QWidget* widget,QPoint point){
        auto at=widget->mapTo(&ui,point);
        for(auto type:{QEvent::MouseButtonPress,QEvent::MouseButtonRelease}){
            QMouseEvent ev(type,at,ui.mapToGlobal(at),Qt::LeftButton,type==QEvent::MouseButtonPress?Qt::LeftButton:Qt::NoButton,Qt::NoModifier);
            QApplication::sendEvent(ui.windowHandle(),&ev);
            QApplication::processEvents();
        }
    };
    auto tap=[&](QWidget* w){mouse(w,w->rect().center());};
    auto field=[&](QPoint cell){
        auto view=ui.scene->views().first();
        mouse(view->viewport(),view->mapFromScene(ui.scene->screenPosition(cell)));
    };
    auto snap=[&](QString file){
        ui.receiveFrame(frame);ui.presentLatest();
        QApplication::processEvents();ui.grab().save(file+".png");
    };

    for(int stage=1;stage<=4;++stage){
        level=stage;
        double hp=0,speed=0,interval=1;
        for(frame.wave=1;frame.wave<=4+stage;++frame.wave){
            if(healthScale()<=hp || movementRate()<=speed || spawnInterval()>=interval)return 120;
            hp=healthScale();speed=movementRate();interval=spawnInterval();
        }
    }
    level=1;frame.wave=0;
    QApplication::processEvents();snap("home");
    for(int i=0;i<2;i++){
        QTimer::singleShot(100,[i]{
            auto dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(dlg){dlg->grab().save(i?"towers.png":"enemies.png");if(auto tab=dlg->findChild<QPushButton*>("chiefTab")){tab->click();dlg->grab().save("chiefs.png");}dlg->reject();}
        });
        tap(i?ui.towerBook:ui.monsterBook);
    }
    const QVector<QPoint> vacantCells{{6,3},{8,5},{6,3},{6,3}};
    for(int n=1;n<=4;++n){
        begin(n);
        QApplication::processEvents();auto cell=vacantCells[n-1];int gold=frame.gold;
        field(cell);snap("build"+QString::number(n));
        if(!ui.scene->selected || !ui.towerButtons[0]->isVisible())return 80+n;
        tap(ui.towerButtons[0]);
        if(frame.towers.size()!=1 || frame.gold!=gold-70)return 84+n;
        field(cell);tap(ui.upgradeButton);if(frame.towers[0].level!=2)return 88+n;
        tap(ui.sellButton);if(!frame.towers.empty())return 92+n;
        if(n==4){
            field(cell);tap(ui.towerButtons[0]);frame.faults.append({cell,.1,.3,false});
            tick(.11);if(!frame.towers.empty() || vacant(cell))return 97;
            tick(.21);if(!vacant(cell))return 98;
            ui.receiveFrame(frame);ui.presentLatest();field(cell);tap(ui.towerButtons[0]);if(frame.towers.empty())return 99;
            for(int j=0;j<1150;j++){
                tick(1./90);
                if(j==930)snap("warning");
            }
            snap("collapse");
            QSet<QPoint> seen;
            if(frame.faults.size()<11 || frame.faults.size()>14)return 107;
            for(auto& fault:frame.faults){
                if(seen.contains(fault.cell) || !map.buildable.contains(fault.cell))return 108;
                seen.insert(fault.cell);
            }
            if(frame.faults.empty() || !frame.faults.first().down)return 100;
        }
        playing=false;
        ui.pages->setCurrentIndex(0);QApplication::processEvents();
    }
    begin(4);frame.gold=1000;snap("limit-start");
    for(int x=12;x<=14;x++){field({x,4});tap(ui.towerButtons[2]);}
    field({15,4});snap("cap");
    if(cannonCount(frame)!=3 || ui.towerButtons[2]->isEnabled())return 114;
    Command extra{Action::Build};extra.towerType="bomb";extra.cell={15,4};
    handle(extra);if(frame.gold!=580 || cannonCount(frame)!=3)return 115;
    field({2,2});field({12,4});tap(ui.sellButton);
    field({15,4});if(!ui.towerButtons[2]->isEnabled())return 116;
    tap(ui.towerButtons[2]);if(cannonCount(frame)!=3)return 117;
    frame.faults.append({{15,4},.1,.3,false});tick(.11);
    if(cannonCount(frame)!=2)return 118;
    extra.cell={12,4};handle(extra);if(cannonCount(frame)!=3)return 119;
    playing=false;ui.pages->setCurrentIndex(0);QApplication::processEvents();
    tap(ui.playButton);
    if(!playing || level!=1 || ui.kit.size()!=3)return 12;
    for(int i=0;i<430;i++)tick(1./90);
    if(spawned || frame.wave)return 51;
    handle({Action::Pause});auto before=frame.countdown;tick(1);
    if(before!=frame.countdown)return 52;
    handle({Action::Resume});
    for(int i=0;i<30;i++)tick(1./90);
    if(spawned!=1 || count!=14)return 53;
    for(int i=0;i<9000 && playing;i++)tick(1./90);
    if(playing||ui.unlocked!=1)return 13;
    for(int n=1;n<=4;n++){
        if(n==1){
            tap(ui.restartButton);
        }else{
            if(ui.pages->currentWidget()!=ui.bonusPage || QSet<int>(offered.begin(),offered.end()).size()!=3)return 14;
            waitForEvents(400);
            snap("bonus"+QString::number(n));
            if(ui.bonusPage->depart->isEnabled())return 103;
            tap(ui.bonusPage->cards[n-2]);
            if(n==2){
                tap(ui.bonusPage->picks[3]);tap(ui.bonusPage->picks[1]);
                if(ui.bonusPage->loadout().size()!=3 || ui.bonusPage->loadout()[1].id!="sun")return 104;
            }
            if(n==3){tap(ui.bonusPage->picks[1]);tap(ui.bonusPage->picks[3]);}
            snap("chosen"+QString::number(n));
            tap(ui.bonusPage->depart);
            if(!changing || !curtain->isVisible())return 102;
            fade.setCurrentTime(930);
            if(curtain->opacity<.99 || level!=n || frame.countdown!=5)return 57;
            if(frame.health!=10 || frame.shield!=3*heartBonus)return 105;
            if(n==2 && (ui.kit[1].id!="sun" || !ui.scene->towerIcons.contains("sun")))return 106;
            snap("transition"+QString::number(n));
            if(!waitFor([&]{return !changing;},2400))return 58;
            if(attackBonus+hasteBonus+goldBonus+heartBonus+lootBonus+waveBonus!=n-1)return 59;
        }
        if(!playing || level!=n)return 15;
        auto c=vacantCells[n-1];field(c);field({2,1});
        if(ui.scene->selected.has_value())return 60;
        QVector<QPoint> spots=n==2?QVector<QPoint>{{8,5},{13,5},{5,3},{16,5},{5,2},{4,6},{9,3},{13,6},{12,5},{7,5},{8,3},{10,5}}:
            n==3?QVector<QPoint>{{6,3},{12,6},{7,0},{11,9},{5,3},{13,6},{11,0},{7,9},{9,0},{9,9},{4,3},{12,9},{14,6},{8,0},{10,9}}:
            n==4?QVector<QPoint>{{13,4},{13,6},{15,4},{15,5},{6,3},{6,6},{8,4},{8,5},{12,4},{12,5},{5,3},{5,6},{3,4},{3,5},{14,4},{14,5},{16,2},{16,7}}:
            QVector<QPoint>{{10,5},{12,5},{9,5},{10,7},{8,5},{13,5},{10,3},{7,5},{6,5}};
        auto defend=[&]{
            for(auto& f:frame.faults)if(!f.down){
                for(auto t:frame.towers)if(t.cell==f.cell){
                    Command sell{Action::Sell};sell.towerId=t.id;handle(sell);break;
                }
            }
            for(int j=0;j<spots.size();++j){
                auto pos=spots[j];
                if(!vacant(pos) || std::any_of(frame.faults.begin(),frame.faults.end(),[&](auto f){return f.cell==pos;}))continue;
                Command build{Action::Build};build.cell=pos;build.towerType=ui.kit[(j+2)%3].id;
                if(build.towerType=="bomb" && cannonCount(frame)>=cannonLimit)build.towerType="bottle";
                handle(build);
            }
        };
        for(int w=1;w<=frame.totalWaves;w++){
            defend();
            for(int j=0;j<frame.towers.size();j++){
                Command c{Action::Upgrade};c.towerId=frame.towers[j].id;handle(c);
            }
            if(frame.countdown!=(w==1?5:3))return 54;
            for(int i=0;i<800 && frame.canNextWave;i++)tick(1./90);
            if(frame.wave!=w)return 55;
            for(int i=0;i<6500 && playing && !frame.canNextWave;i++){
                tick(1./90);
                if(i%90==0 && n==4)defend();
                if(i==796 && w==4){
                    if(!frame.enemies.isEmpty())frame.focus=FocusTarget{"enemy",frame.enemies.last().id.toInt()};
                    snap("map"+QString::number(n));frame.focus.reset();
                }
            }
            qWarning("level %d wave %d hp %d towers %d",n,w,frame.health,int(frame.towers.size()));if(frame.health<=0 || (playing && !frame.canNextWave))return 20+n;
        }
        if(playing || (n<4 && ui.pages->currentWidget()!=ui.bonusPage))return 30+n;
    }
    if(ui.advance->isVisible() || ui.resultTitle->text()!="四关全胜")return 34;
    snap("victory");
    // Damage unit checks assume a fresh run with no global perks.
    attackBonus=hasteBonus=goldBonus=heartBonus=lootBonus=waveBonus=0;
    ui.kit={stock[1],stock[2],stock[3]};begin(1);
    frame.enemies.clear();
    auto add=[&](K k,int id,double x){frame.enemies.append({QString::number(id),k,{x,1},100,100});};
    add(K::Frost,51,1);add(K::Splitter,52,2);
    frame.towers.append({"90","moon",{1,0}});
    auto& tower=frame.towers[0];fire(tower,.01);
    for(int j=0;j<90 && !shots.empty();j++)if(!fly(shots[0],.01))shots.clear();
    if(frame.enemies[0].health>=90 || frame.enemies[1].health>=90 || !frame.enemies[1].slow)return 41;
    if(qAbs(qAbs(tower.bearing)-180)>1e-4)return 61;
    tower.type="fan";tower.cell={0,1};tower.cooldown=0;fire(tower,.01);
    frame.obstacles={{{1,1},ObstacleKind::SmallRock,1,200,200,{},"70"},{{2,1},ObstacleKind::Fence,1,200,200,{},"71"},{{8,5},ObstacleKind::Fence,1,200,200,{},"72"}};
    auto hp=frame.enemies[1].health;
    for(int j=0;j<60 && !shots.empty();j++)if(!fly(shots[0],.01))shots.clear();
    if(frame.enemies[1].health>=hp)return 42;
    if(frame.obstacles[0].health!=178 || frame.obstacles[1].health!=178 || frame.obstacles[2].health!=200)return 62;
    tower.type="sun";tower.cooldown=0;fire(tower,.01);
    for(int i=0;i<55 && !shots.empty();++i)if(!fly(shots[0],.01))shots.clear();
    if(frame.enemies[1].health>hp-42 || frame.obstacles[1].health!=158)return 43;
    tower.type="bomb";tower.cooldown=0;fire(tower,.01);
    for(int i=0;i<80 && !shots.empty();++i)if(!fly(shots[0],.01))shots.clear();
    if(frame.obstacles[0].health>=158 || frame.obstacles[1].health>=158 || frame.obstacles[2].health!=200)return 63;
    for(auto& e:frame.enemies)e.health=0;
    reap();
    if(tower.frost<=0 || frame.enemies.size()!=2 || frame.enemies[0].kind!=K::Mini)return 44;
    begin(3);Command build{Action::Build};build.cell={4,3};build.towerType="fan";handle(build);
    handle({Action::RotatePlatforms});
    if(frame.towers.empty() || frame.towers.first().cell!=QPoint(4,6))return 45;
    spawn();auto start=frame.enemies.first().position;
    tick(.01);if(!ui.scene->rotating() || frame.enemies.first().position==start)return 64;
    begin(1);spawn();spawn();bool teleported=false;
    for(int i=0;i<1200;i++){move(frame.enemies[0],.01);teleported|=frame.enemies[0].warp>0;}
    if(!teleported)return 46;
    begin(1);
    for(auto pair:QVector<QPair<int,QPoint>>{{1,{6,3}},{2,{9,3}},{3,{8,3}}}){
        Command c{Action::Build};c.cell=pair.second;c.towerType=stock[pair.first].id;handle(c);
    }
    // Arrange a shared target on the middle lane so all three effects can overlap.
    Enemy sample{"500",K::Tank,{7,4},900,900};sample.route=1;sample.distance=6;sample.progress=6;
    frame.enemies<<sample;
    bool fan=false,sun=false,moon=false;
    for(int i=0;i<2100;i++){
        tick(1./90);
        bool blade=false,ring=false;
        for(auto& m:frame.missiles){blade|=m.type=="fan";moon|=m.type=="moon";}
        for(auto& s:frame.effects)ring|=s.type=="sun" && s.age>.16;
        if(blade && ring && !sun)snap("sun-fan");
        fan|=blade;sun|=blade && ring;
    }
    if(!fan || !sun || !moon)return 56;
    // Levels stay independent while buffs apply globally.
    attackBonus=1;heartBonus=1;
    begin(1);frame.health=6;frame.shield=0;begin(2);
    if(frame.health!=10 || frame.shield!=3 || attackBonus!=1)return 110;
    frame.wave=1;spawn();auto& leak=frame.enemies.first();
    leak.leg=1;leak.distance=paths[leak.route][1].length()-.001;
    move(leak,.01);
    if(frame.health!=10 || frame.shield!=2)return 111;
    begin(3);if(frame.health!=10 || frame.shield!=3)return 112;
    begin(1);if(frame.health!=10 || frame.shield!=3 || attackBonus!=1)return 113;
    attackBonus=heartBonus=0;
    for(int n=1;n<=4;n++){
        auto setup=[&]{
            ui.kit={stock[0],stock[1],stock[2]};
            begin(n);frame.wave=frame.totalWaves;frame.canNextWave=false;count=1;spawn();
            frame.towers={{"201","bottle",{4,3}},{"202","sun",{6,3}},{"203","fan",{16,7}}};
            if(n==4)frame.towers={{"201","bottle",{12,4}},{"202","sun",{13,4}},{"203","fan",{3,5}}};
            auto& boss=frame.enemies.first();boss.position=paths[boss.route][0].pointAtPercent(.52);
            hit(boss,boss.maxHealth*.36);
        };
        setup();
        auto& b=frame.boss;
        if(b.cast!=2.5 || b.skill!=n)return 130+n;
        auto& boss=frame.enemies.first();boss.warp=.1;updateBoss(.05);if(b.cast!=2.5)return 140+n;
        boss.warp=0;hit(boss,boss.maxHealth*.08);auto pos=boss.position;move(boss,.1);
        if(b.cast || !b.stun || boss.position!=pos)return 150+n;
        updateBoss(1.01);hit(boss,1);if(b.cast || b.stun)return 160+n;
        setup();frame.effects.clear();frame.enemies.first().hurt=0;frame.clock=1.3;updateBoss(1.3);snap("charge"+QString::number(n));
        updateBoss(1.21);for(auto& effect:frame.effects)effect.age=.18;snap("skill"+QString::number(n));
        if(n==1){
            auto& e=frame.enemies.first();double hp=e.health;hit(e,10);
            if(e.health!=hp || b.armor<=0)return 171;
            updateBoss(4.1);if(b.armor)return 172;
        }else if(n==2){
            if(frame.enemies.size()!=2 || !b.pending)return 173;
            updateBoss(.61);if(frame.enemies.size()!=3 || b.pending)return 174;
            int gold=frame.gold;for(auto& e:frame.enemies)if(e.summoned)e.health=0;
            reap();if(frame.gold!=gold || frame.enemies.size()!=1)return 175;
        }else if(n==3){
            auto& t=frame.towers[0];t.cooldown=1;fire(t,.1);
            if(qAbs(t.cooldown-.94)>.001)return 176;
            handle({Action::RotatePlatforms});fire(frame.towers[0],.1);
            if(qAbs(frame.towers[0].cooldown-.84)>.001)return 177;
        }else{
            if(frame.towers[0].disabled!=2 || frame.towers[1].disabled!=2 || frame.towers[2].disabled)return 178;
            auto& e=frame.enemies.first();if(auto* bs=bossState(e))bs->used=false;frame.faults.append({{1,1},1,5,false});
            startCast(e);if(b.cast)return 179;
            frame.faults.clear();startCast(e);if(!b.cast)return 180;
        }
    }
    // Command-code jump keeps global perks; defeat restarts the current level from wave 1.
    jumpTo(3);
    if(level!=3 || frame.health!=10 || frame.wave!=0)return 190;
    attackBonus=2;goldBonus=1;
    frame.wave=2;frame.canNextWave=false;frame.gold=321;
    frame.towers={{"901","bottle",{4,3}}};
    frame.health=0;finish(false);ui.presentLatest();
    if(ui.retryButton->isHidden() || !ui.retryButton->text().contains("第 1 波"))return 191;
    ui.retryButton->click();ui.presentLatest();
    if(!playing || level!=3 || frame.wave!=0 || !frame.towers.isEmpty()
       || frame.health!=10 || attackBonus!=2 || goldBonus!=1
       || frame.gold!=700+150*goldBonus || ui.pages->currentIndex()!=1)return 192;
    // Final stage fields two independent bosses on the last wave.
    jumpTo(4);frame.wave=frame.totalWaves;frame.canNextWave=false;
    count=10+level+frame.wave*3;spawned=0;frame.bosses.clear();
    for(int i=0;i<count;i++)spawn();
    int bosses=0;
    for(const auto& e:frame.enemies)if(e.kind==K::Boss)++bosses;
    if(frame.bosses.size()!=2 || bosses!=2 || !frame.bosses[0].elite || frame.bosses[1].elite
       || frame.bosses[0].id==frame.bosses[1].id)return 194;
    frame.clock=2;for(auto& b:frame.bosses){b.entry=1.2;b.used=true;b.cast=0;}
    for(auto& e:frame.enemies){
        if(e.kind!=K::Boss)continue;
        auto& legs=paths[e.route];
        e.position=legs[0].pointAtPercent(.28);e.progress=40;
    }
    snap("twinboss");
    for(auto& e:frame.enemies)if(e.id.toInt()==frame.bosses[0].id){e.health=0;break;}
    reap();
    if(frame.bosses[0].death<=0)return 195;
    updateBoss(.05);
    if(frame.bosses.size()<2)return 196;
    jumpTo(1);
    if(level!=1 || frame.health!=10 || attackBonus!=2)return 193;
    playing=false;
    return 0;
}








