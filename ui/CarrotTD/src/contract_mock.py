"""Protocol-v1 local fixture for the Qt interface acceptance run."""
import json
import math
import queue
import sys
import threading
import time

vertices = [(0, 4), (6, 4), (6, 8), (12, 8), (12, 2), (15, 2)]
route = [vertices[0]]
for x, y in vertices[1:]:
    while route[-1] != (x, y):
        a, b = route[-1]
        route.append((a + (x > a) - (x < a), b + (y > b) - (y < b)))
prices = {"arrow": 60, "slow": 60, "bomb": 90}
upgrades = {"arrow": (50, 80), "slow": (50, 80), "bomb": (70, 100)}


def emit(kind, **values):
    print(json.dumps(dict(type=kind, **values), ensure_ascii=False), flush=True)


class Match:
    def __init__(self):
        self.tick = self.wave = self.kills = self.leaks = 0
        self.gold, self.hp, self.speed = 200, 20, 1
        self.paused = self.ended = False
        self.towers, self.enemies, self.bullets = {}, {}, []
        self.serial = self.remaining = self.wait = 0
        emit("map", id=1, name="第一关·林间小道", grid=dict(width=16, height=10),
             path=vertices, start=route[0], end=route[-1])
        emit("config", towers=[dict(type=k, name=n, cost=prices[k], icon="tower_"+k)
             for k, n in zip(prices, ["箭塔", "冰塔", "南瓜炮"])],
             enemies=[dict(type=k, name=n, icon="enemy_"+k) for k,n in
                      [("grunt","小兵"), ("runner","快跑者")]])
        self.frame()

    def uid(self):
        self.serial += 1
        return self.serial

    def frame(self):
        emit("state", tick=self.tick, gold=self.gold, hp=self.hp, wave=self.wave,
             paused=self.paused, speed=self.speed, towers=list(self.towers.values()),
             enemies=[e[:6] for e in self.enemies.values()], bullets=self.bullets)

    def next_wave(self):
        self.wave += 1
        self.remaining = 2 + self.wave
        self.wait = 0

    def command(self, c):
        k = c["type"]
        if k == "pause": self.paused = True
        elif k == "resume": self.paused = False
        elif k == "set_speed": self.speed = c["value"]
        elif k == "next_wave" and not self.enemies and not self.remaining and self.wave < 3 and c["wave_index"] == self.wave+1:
            self.next_wave()
        elif k == "place_tower":
            x,y = c["cell"]
            if any(t[2:4]==[x,y] for t in self.towers.values()):
                emit("info",code="occupied",cell=[x,y],tick=self.tick)
                return
            cost = prices[c["tower_type"]]
            if (x,y) in route or not (0<=x<16 and 0<=y<10) or self.gold<cost:
                emit("info", message="该格不可建造或金币不足"); return
            i=self.uid()
            self.towers[i]=[i,c["tower_type"],x,y,1]
            self.gold-=cost
        elif k in ("upgrade_tower","sell_tower") and c["tower_id"] in self.towers:
            t=self.towers[c["tower_id"]]
            costs=[prices[t[1]], *upgrades[t[1]]]
            if k=="sell_tower":
                refund = sum(costs[:t[4]]) * 3 // 5
                self.gold += refund
                emit("gold", tick=self.tick, delta=refund, total=self.gold)
                del self.towers[t[0]]
            elif t[4]<3 and self.gold>=costs[t[4]]:
                self.gold-=costs[t[4]]
                t[4]+=1
            else: emit("info",message="无法升级"); return
        else: emit("info",message="当前无法执行该操作"); return
        self.frame()

    def step(self):
        self.tick+=1
        self.bullets=[]
        if self.remaining and self.tick%20==0:
            i=self.uid()
            self.enemies[i]=[i,"runner" if self.remaining%2 else "grunt",.5,4.5,20,20,0.]
            self.remaining-=1
        for i,e in list(self.enemies.items()):
            e[6]+=.1 if e[1]=="runner" else .075
            n=int(e[6])
            if n>=len(route)-1:
                self.hp-=1;self.leaks+=1;del self.enemies[i];continue
            a,b=route[n:n+2]
            for axis in (0,1): e[axis+2]=.5+a[axis]+(b[axis]-a[axis])*(e[6]-n)
        if self.tick%12==0:
            for t in self.towers.values():
                for i,e in list(self.enemies.items()):
                    if math.dist((t[2]+.5,t[3]+.5),e[2:4])<=3:
                        self.bullets.append([self.uid(),(t[2]+.5+e[2])/2,(t[3]+.5+e[3])/2,i])
                        e[4]-=5*t[4]
                        if e[4]<=0:
                            del self.enemies[i];self.gold+=10;self.kills+=1
                        break
        if not self.enemies and not self.remaining and self.wave:
            if self.wave==3 or self.hp<=0:
                self.ended=True
                emit("result",tick=self.tick,win=self.hp>0,kills=self.kills,leaks=self.leaks,
                     gold_left=self.gold,hp_left=self.hp,duration_ticks=self.tick)
            else:
                self.wait+=1
                if self.wait>=90:self.next_wave()


def main():
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    inbox=queue.Queue()
    def read():
        for line in sys.stdin:inbox.put(json.loads(line))
        inbox.put({"type":"exit"})
    threading.Thread(target=read,daemon=True).start()
    match=None
    next_tick=time.monotonic()
    while True:
        try:
            c=inbox.get(timeout=max(0,next_tick-time.monotonic()))
            if c["type"]=="exit":emit("BYE");return
            if c["type"]=="HELLO":emit("HELLO_ACK",protocol_version=1)
            elif c["type"]=="start":match=Match()
            elif match and not match.ended:match.command(c)
        except queue.Empty:pass
        if time.monotonic()>=next_tick:
            next_tick=time.monotonic()+1/30
            if match and not match.ended and not match.paused:
                for _ in range(match.speed):
                    match.step()
                    if match.ended:break
                if not match.ended:match.frame()


if __name__=="__main__":
    main()
