    // A single boss per stage. Timers advance only in simulation time.
    void startCast(Enemy& e){
        auto& b=frame.boss;
        if(b.used || e.health<=0 || e.health>e.maxHealth*.65 || e.warp>0)return;
        if(map.cloud)for(const auto& f:frame.faults)if(!f.down)return;
        b.used=true;b.cast=2.5;b.skill=level;
        if(level==2)b.lane=1-e.route%2;
        if(level==3){
            int best=0;
            for(auto area:map.platforms->strips){
                if(frame.platformsFlipped)area.moveTopLeft(map.platforms->opposite(area.topLeft()));
                int strength=0;
                for(const auto& t:frame.towers)if(area.contains(t.cell))strength+=t.level;
                if(strength>best){best=strength;b.zone=area;}
            }
            if(!best)b.skill=1;
        }
    }
    void breakArmor(Enemy& e){
        auto& b=frame.boss;
        b.armor=b.armorTime=0;fx(e.position,"shards",1,.55);
    }
    void bossDamage(Enemy& e,double& power){
        auto& b=frame.boss;
        if(b.armor>0){
            double absorbed=qMin(power,b.armor);power-=absorbed;b.armor-=absorbed;
            if(b.armor<=0)breakArmor(e);
        }
        if(b.cast>0){
            b.damage+=power;
            if(b.damage+1e-8>=.08*e.maxHealth){
                b.cast=0;b.stun=1;fx(e.position,"interrupt",1,.7);
            }
        }
    }
    void releaseSkill(Enemy& e){
        auto& b=frame.boss;
        b.flash=1;
        switch(b.skill){
        case 1:b.armor=e.maxHealth*.12;b.armorTime=4;fx(e.position,"plating",1,.55);break;
        case 2:b.pending=2;b.delay=0;break;
        case 3:b.grid=4;break;
        case 4:{
            fx(e.position,"quake",1,.8);
            QVector<Tower*> targets;
            for(auto& t:frame.towers)targets<<&t;
            std::stable_sort(targets.begin(),targets.end(),[&](Tower* a,Tower* t){
                return dist(e.position,a->cell)<dist(e.position,t->cell);
            });
            for(int i=0;i<qMin(2,int(targets.size()));++i){
                auto t=targets[i];t->disabled=2;
                frame.effects.append({e.position,t->cell,"shock",0,.48,1});
            }
            break;
        }}
    }
    void updateBoss(double dt){
        auto& b=frame.boss;
        if(!b.stage)return;
        auto decay=[dt](double& t){t=qMax(0.,t-dt);};
        decay(b.grid);decay(b.flash);decay(b.stun);decay(b.entry);decay(b.death);
        if(auto e=find(b.id)){
            if(b.armorTime>0){decay(b.armorTime);if(!b.armorTime)breakArmor(*e);}
            if(b.cast>0){
                if(e->warp<=0){decay(b.cast);if(!b.cast)releaseSkill(*e);}
            }else startCast(*e);
        }
        if(b.pending && (b.delay-=dt)<=0){
            Enemy runner{QString::number(++serial),K::Runner,paths[b.lane][0].pointAtPercent(0)};
            runner.health=runner.maxHealth=monsterSpec(K::Runner).health*healthScale();
            runner.route=b.lane;runner.summoned=true;runner.stride=serial*1.73;
            frame.enemies<<runner;--b.pending;b.delay=.6;fx(runner.position,"sprout",1,.75);
        }
    }
