import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Wedge, Circle
import math
NAVY="#1F3A5F"; LIGHT="#E6EEF8"; TEAL="#2A9D8F"; AMBER="#E9A23B"; GREY="#7C93B3"
plt.rcParams["font.family"]="DejaVu Sans"

# --- DET ring buffer: 8 slots, 10 errors reported -> slots 0,1 overwritten
fig,ax=plt.subplots(figsize=(7,7),dpi=200); ax.set_aspect("equal"); ax.axis("off")
n=8; head=2  # after 10 writes, next write at slot 2
cont={0:"#9",1:"#10",2:"#3 (oldest)",3:"#4",4:"#5",5:"#6",6:"#7",7:"#8"}
for i in range(n):
    a0=90-i*45-45; a1=90-i*45
    older = (i-head)%n   # 0 = oldest
    col = TEAL if older==n-1 else (AMBER if older==0 else LIGHT)
    ax.add_patch(Wedge((0,0),1.0,a0,a1,width=0.42,facecolor=col,edgecolor=NAVY,linewidth=2))
    m=math.radians((a0+a1)/2)
    ax.text(0.79*math.cos(m),0.79*math.sin(m),f"{i}",ha="center",va="center",fontsize=18,fontweight="bold",color=NAVY)
    lab=cont[i].split(" ")[0]
    ax.text(1.25*math.cos(m),1.25*math.sin(m),lab,ha="center",va="center",fontsize=15,color=NAVY)
ax.text(0,0.14,"8 entries",ha="center",fontsize=14,color=NAVY,fontweight="bold")
ax.text(0,-0.05,"Head = 2\nStored = 8\nTotal = 10",ha="center",va="top",fontsize=11,color=NAVY)
ax.set_xlim(-1.55,1.55); ax.set_ylim(-1.45,1.45)
ax.text(-1.5,-1.4,"■ newest (#10 in slot 1)   ■ oldest (#3 in slot 2)",fontsize=1,alpha=0)
fig.savefig("f01_det_ring.png",bbox_inches="tight",facecolor="white"); plt.close(fig)

# --- OS timeline 0..200 ms
fig,ax=plt.subplots(figsize=(13,4.6),dpi=200)
T=200
ax.set_xlim(0,T); ax.set_ylim(-0.5,4.6)
rows=[("SysTick",3.7),("10 ms alarm\n→ OsTask_Bsw10ms (prio 2)",2.6),("100 ms alarm\n→ OsTask_App100ms (prio 1)",1.5),("LED LD1 (PA5)",0.4)]
for name,y in rows:
    ax.text(-4,y+0.15,name,ha="right",va="center",fontsize=11,color=NAVY)
    ax.axhline(y,color=GREY,lw=0.8,zorder=0)
for t in range(0,T+1,1):
    ax.plot([t,t],[3.62,3.78],color=GREY,lw=0.4)
for t in range(10,T+1,10):
    ax.plot([t,t],[2.45,2.95],color=NAVY,lw=2.2)
for t in (100,200):
    ax.plot([t,t],[1.35,1.85],color=TEAL,lw=3)
    ax.annotate("",xy=(t,0.75),xytext=(t,1.35),arrowprops=dict(arrowstyle="->",color=TEAL,lw=1.5))
# LED state: starts low; toggles at 100 (high), 200 (low)
ax.step([0,100,200,T],[0.4,0.4+0.0,0.4,0.4],where="post",color=NAVY,lw=0)
ax.fill_between([100,200],[0.1,0.1],[0.1,0.1],color=AMBER)
ax.add_patch(plt.Rectangle((100,0.15),100,0.4,facecolor=AMBER,edgecolor=NAVY,lw=1.2))
ax.text(150,0.35,"on",ha="center",va="center",fontsize=11,color=NAVY)
ax.add_patch(plt.Rectangle((0,0.15),100,0.4,facecolor=LIGHT,edgecolor=NAVY,lw=1.2))
ax.text(50,0.35,"off",ha="center",va="center",fontsize=11,color=NAVY)
ax.text(1,3.95,"1 tick = 1 ms",fontsize=11,color=NAVY)
ax.set_xticks(range(0,T+1,20)); ax.set_xlabel("time (ms)",fontsize=12,color=NAVY)
ax.set_yticks([])
for s in ("top","right","left"): ax.spines[s].set_visible(False)
ax.spines["bottom"].set_color(NAVY); ax.tick_params(colors=NAVY)
fig.savefig("f02_timeline.png",bbox_inches="tight",facecolor="white"); plt.close(fig)

# --- memory/clock budget bar? skip. Layering stack figure of the 'ordre d'init'
