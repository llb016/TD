    void loadOriginalMap() {
        const Level original;
        map.springGarden=true;
        map.paths={{{0,1},{9,1}},{{11,8},{17,8},{17,4},{9,4}},
                   {{0,8},{8,8}},{{12,1},{17,1},{17,4},{9,4}},
                   {{0,1},{4,1},{4,4},{9,4}},
                   {{0,8},{3,8},{3,6},{9,6},{9,4}},
                   {{14,4},{14,6},{9,6}}};
        map.spawns={original.gates[0],original.gates[1]};map.goal=original.goal;
        for(int i=0;i<2;++i) {
            map.portals.append({original.in[i],i,false});
            map.portals.append({original.out[i],i,true});
        }
        for(const auto& barrier:original.barriers)
            map.barriers.append((barrier.pos-Level::center({0,0}))/Level::tile);
        frame.gatesOpen={true,false,true};
        for(int y=0;y<map.rows;++y)for(int x=0;x<map.columns;++x) {
            if(original.buildable({x,y}))map.buildable.append({x,y});
        }
        for(const auto& obstacle:original.obstacles)
            frame.obstacles.append({obstacle.cell,obstacle.kind,obstacle.size(),180,180});
        frame.enemies={{"e1",MonsterKind::Normal,{3,1},90,90},
                       {"e2",MonsterKind::Runner,{2,8},65,65}};
    }
    void loadPlatformMap() {
        map.goal={9,4.5};
        map.spawns={{0,1},{18,1},{0,8},{18,8}};
        map.portals={{{9,1},0,false},{{0,4.5},0,true},{{9,8},1,false},{{18,4.5},1,true}};
        for(int i=0;i<4;++i){
            const auto spawn=map.spawns[i];
            const auto entrance=map.portals[i<2?0:2].cell;
            const auto exit=map.portals[i<2?1:3].cell;
            const double x=i%2?11:7;
            const double y=i<2?2.5:6.5;
            addRoute({{spawn,entrance},{exit,map.goal}});
            addRoute({{spawn,{x,spawn.y()},{x,y},{9,y},map.goal}});
        }
        map.platforms=PlatformLayout{map.goal,{{0,3,7,1},{12,6,7,1}}};
        for(int x=0;x<map.columns;++x) {
            map.buildable.append({x,0});
            map.buildable.append({x,map.rows-1});
        }
        const int bottom=map.rows-1;
        frame.obstacles={
            {{5,0},ObstacleKind::SmallRock,1,80,80},
            {{14,0},ObstacleKind::Fence,1,60,60},
            {{5,bottom},ObstacleKind::Well,1,100,100},
            {{14,bottom},ObstacleKind::SmallRock,1,80,80}
        };
        
    }
    void loadReturnMap(){
        map.creekValley=true;
        map.goal={2,6};map.spawns={{4,2},{1,4}};
        map.portals={{{17,2},0,false},{{16,8},0,true}};
        addRoute({{{4,2},{17,2}},{{16,8},{10,8},{10,6},map.goal}});
        addRoute({{{1,4},{16,4},{16,6},map.goal}});
        frame.obstacles={
            {{2,1},ObstacleKind::Tree,2,180,180},{{7,0},ObstacleKind::LargeRock,2,180,180},
            {{14,0},ObstacleKind::Tree,2,180,180},{{3,7},ObstacleKind::LargeRock,2,180,180},
            {{17,7},ObstacleKind::Tree,2,180,180},
            {{10,1},ObstacleKind::Fence,1,60,60},{{7,3},ObstacleKind::SmallRock,1,80,80},
            {{14,3},ObstacleKind::Well,1,100,100},{{4,5},ObstacleKind::Fence,1,60,60},
            {{8,7},ObstacleKind::SmallRock,1,80,80},{{17,6},ObstacleKind::SmallRock,1,80,80},
            {{0,6},ObstacleKind::Well,1,100,100},{{11,5},ObstacleKind::SmallRock,1,80,80},
            {{13,7},ObstacleKind::Fence,1,60,60},{{6,9},ObstacleKind::Fence,1,60,60},
            {{18,3},ObstacleKind::SmallRock,1,80,80}
        };
        for(int y=0;y<map.rows;++y)for(int x=0;x<map.columns;++x){
            // The waterfall and the right-hand pool occupy the edge of the build grid.
            if((x<=1 && y<=2) || (x==map.columns-1 && y==5))continue;
            bool road=false;
            for(const auto& leg:map.paths)for(int i=1;i<leg.size();++i)
                road |= QRect(leg[i-1].toPoint(),leg[i].toPoint()).normalized().contains({x,y});
            if(!road)map.buildable.append({x,y});
        }
    }
