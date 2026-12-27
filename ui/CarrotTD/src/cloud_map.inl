    double faultTime=0;
    int clusterID=0;
    void loadCloudMap(){
        map.cloud=true;map.goal={18,4.5};map.spawns={{0,2},{0,7}};
        QSet<QPoint> roads;
        for(int lane=0;lane<2;++lane){
            for(int shortcut=0;shortcut<2;++shortcut){
                QVector<QPointF> route{{0,2},{4,2},{4,4},{7,4}};
                if(shortcut)route<<QPointF(7,3);
                else route<<QPointF(7,1)<<QPointF(12,1);
                route<<QPointF(12,3)<<QPointF(16,3)<<QPointF(16,4.5)<<QPointF(18,4.5);
                if(lane)for(auto& c:route)c.setY(9-c.y());
                if(!shortcut)map.paths<<route;
                QPainterPath path(route.first());
                for(int i=1;i<route.size();i++){
                    path.lineTo(route[i]);
                    QRectF bounds(route[i-1],route[i]);
                    bounds=bounds.normalized().adjusted(-.51,-.51,.51,.51);
                    for(int y=0;y<10;y++)for(int x=0;x<19;x++)if(bounds.contains(QPointF(x,y)))roads.insert({x,y});
                }
                paths.append(QVector<QPainterPath>{path});
            }
        }
        for(int y=0;y<10;y++)for(int x=0;x<19;x++)
            if(!roads.contains({x,y}) && !((y==0 || y==9) && (x==0 || x==18)))map.buildable<<QPoint(x,y);
        frame.obstacles={
            {{1,0},ObstacleKind::Tree,2,165,165},{{14,0},ObstacleKind::LargeRock,2,170,170},
            {{2,4},ObstacleKind::Well,1,85,85},{{6,2},ObstacleKind::Fence,1,70,70},
            {{13,5},ObstacleKind::SmallRock,1,90,90},{{15,7},ObstacleKind::Fence,1,70,70},
            {{5,8},ObstacleKind::Well,1,80,80},{{17,2},ObstacleKind::SmallRock,1,75,75},
            {{1,8},ObstacleKind::LargeRock,2,170,170},{{16,8},ObstacleKind::Tree,2,165,165}
        };
        faultTime=10;
    }
    void faults(){
        auto rng=randomSource();
        for(int i=frame.faults.size()-1;i>=0;--i){
            auto& f=frame.faults[i];
            if(!f.down && frame.clock>=f.breakAt){
                f.down=true;
                for(int j=frame.towers.size()-1;j>=0;j--)if(frame.towers[j].cell==f.cell){
                    frame.towers.removeAt(j);fx(f.cell,"burst",.85);
                }
                if(ui.scene->selected && *ui.scene->selected==f.cell)ui.scene->selected.reset();
            }
            if(frame.clock>=f.restoreAt){fx(f.cell,"aqua",.55);frame.faults.removeAt(i);}
        }
        if(frame.clock<faultTime)return;
        for(const auto& b:frame.bosses)if(b.cast>0 || b.flash>0)return;
        faultTime=frame.clock+9+rng->bounded(5);
        QVector<QPoint> available;
        for(auto c:map.buildable){
            bool valid=!frame.broken(c);
            for(auto& o:frame.obstacles)if(o.bounds().contains(c))valid=false;
            if(valid)available<<c;
        }
        // Each connected patch collapses and recovers together.
        static const QVector<QVector<QPoint>> shapes{
            {{0,0}},{{0,0},{1,0}},{{0,0},{1,0},{2,0}},{{0,0},{0,1},{1,1}},
            {{0,0},{0,1},{1,0},{1,1}},{{0,0},{1,0},{2,0},{1,1}},
            {{0,0},{1,0},{2,0},{3,0}},
            {{0,0},{1,0},{2,0},{0,1},{0,2}},
            {{0,0},{1,0},{2,0},{0,1},{1,1},{2,1}},
            {{0,0},{1,0},{2,0},{3,0},{0,1},{1,1},{2,1},{3,1}},
            {{0,0},{1,0},{2,0},{0,1},{1,1},{2,1},{0,2},{1,2},{2,2}}
        };
        int budget=11+frame.wave/2+rng->bounded(4);
        for(int group=0;budget>0 && !available.isEmpty();++group){
            int pattern=group==0?8+rng->bounded(3):2+rng->bounded(7);
            while(shapes[pattern].size()>budget)--pattern;
            QVector<QPoint> patch;
            for(int kind=pattern;kind>=0 && patch.isEmpty();--kind){
                int start=rng->bounded(int(available.size()));
                int orientation=rng->bounded(4);
                for(int k=0;k<available.size() && patch.isEmpty();k++){
                    auto base=available[(start+k)%available.size()];
                    for(int rot=0;rot<4 && patch.isEmpty();++rot){
                        for(auto offset:shapes[kind]){
                            for(int turn=0;turn<(orientation+rot)%4;++turn)offset={-offset.y(),offset.x()};
                            QPoint c=base+offset;
                            if(!available.contains(c)){patch.clear();break;}
                            patch<<c;
                        }
                    }
                }
            }
            double restore=frame.clock+7.5+rng->bounded(4);
            ++clusterID;
            QPointF mean;
            for(auto c:patch)mean+=c;
            mean/=patch.size();
            QPoint anchor=*std::min_element(patch.begin(),patch.end(),[&](QPoint a,QPoint b){
                return QLineF(a,mean).length()<QLineF(b,mean).length();
            });
            for(auto c:patch){
                available.removeOne(c);--budget;
                frame.faults.append({c,frame.clock+2.5,restore,false,clusterID,c==anchor});
            }
        }
    }
