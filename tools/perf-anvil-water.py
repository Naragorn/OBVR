#!/usr/bin/env python3
"""Frame and GPU times of a perf-anvil-water run (tools/hand-scripts/perf-anvil-water-1024.txt,
-2048.txt), cut by the run's marks: each head direction, the whole sweep, and the hold on the
harbour after it ("still"). The marks' ticks in OBVR.log and the capture's start_tick are one clock.
GPU time is SteamVR's own per frame (compositor.csv total_render_gpu_ms and pre_submit_gpu_ms).

Usage: perf-anvil-water.py <the run's OBVR.log> <the run's OBVR-performance folder>
"""
import csv,sys,re,statistics as st
log,cap=sys.argv[1],sys.argv[2]
marks=[]
for l in open(log,errors='replace'):
    m=re.search(r'HandScript: mark (\S+) \(t=([\d.]+) s.*tick (\d+)\)',l)
    if m: marks.append((m.group(1),int(m.group(3))))
f=list(csv.DictReader(open(cap+"/frames.csv")))
c={r["present_id"]:r for r in csv.DictReader(open(cap+"/compositor.csv"))}
def pct(v,p): 
    v=sorted(v); return v[min(len(v)-1,int(len(v)*p))]
def phase(name,a,b):
    rows=[r for r in f if a<=int(r["start_tick"])<b and r["delivered_mode"].startswith("world")]
    if not rows: print(name,"no frames"); return None
    iv=[int(r["interval_tick"])/1e4 for r in rows]
    cs=[c[r["present_id"]] for r in rows if r["present_id"] in c]
    g=[float(x["total_render_gpu_ms"]) for x in cs]; p=[float(x["pre_submit_gpu_ms"]) for x in cs]
    np=[int(x["num_presents"]) for x in cs]
    out=dict(n=len(rows),fps=len(rows)/((b-a)/1e7),iv_med=st.median(iv),iv_p95=pct(iv,.95),late=100*sum(x>12.5 for x in iv)/len(iv),
             gpu_med=st.median(g),gpu_p95=pct(g,.95),pre_med=st.median(p),over11=100*sum(x>11.1 for x in g)/len(g),np2=100*sum(x>=2 for x in np)/len(np))
    print("%-8s n=%4d fps %5.1f | frame med %5.2f p95 %5.2f late %5.1f%% | gpu med %5.2f p95 %5.2f pre %5.2f >11.1: %5.1f%% | shown twice+ %5.1f%%"%(name,out["n"],out["fps"],out["iv_med"],out["iv_p95"],out["late"],out["gpu_med"],out["gpu_p95"],out["pre_med"],out["over11"],out["np2"]))
    return out
d=dict(marks)
order=["y0","y-45","y-90","y-135","y180","y135","y90","y45"]
for i,n in enumerate(order):
    a=d[n]+5000000  # skip the first half second after the turn
    b=(d[order[i+1]] if i+1<len(order) else d[n]+30000000)
    phase(n,a,b)
phase("SWEEP",d["y0"],d["y45"]+30000000)
phase("still",d["y45"]+40000000,d["done"])
