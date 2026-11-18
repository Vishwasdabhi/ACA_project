"""Generate comparison tables and figures from one completed experiment bundle."""
import argparse
import csv
import json
from pathlib import Path
from statistics import mean
from textwrap import fill

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

MAIN = ["TAGE-SC-L", "LLBP", "LLBP-X"]
COLORS = ["#637488", "#c47a37", "#007c78"]
NAMES = {
    "benchbase-tpcc":"TPCC", "benchbase-twitter":"Twitter", "benchbase-wikipedia":"Wikipedia",
    "charlie.1006518":"Charlie", "dacapo-kafka":"Kafka", "dacapo-spring":"Spring", "dacapo-tomcat":"Tomcat",
    "delta.507252":"Delta", "merced.467915":"Merced", "mwnginxfpm-wiki":"PHPWiki", "nodeapp-nodeapp":"NodeApp",
    "renaissance-finagle-chirper":"Chirper", "renaissance-finagle-http":"HTTP", "whiskey.426708":"Whiskey",
}


def write_csv(path, rows):
    with path.open("w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=rows[0])
        w.writeheader()
        w.writerows(rows)


def figure(out, name, title, ylabel, groups, series, caption, horizontal=False):
    fig, ax = plt.subplots(figsize=(max(6.8,len(groups)*0.67), 4.3), layout="constrained")
    width = 0.78 / len(series)
    for j, (label, values) in enumerate(series):
        pos = [i + (j-(len(series)-1)/2)*width for i in range(len(groups))]
        values = [float("nan") if v is None else v for v in values]
        color = COLORS[MAIN.index(label)] if label in MAIN else COLORS[j%3]
        if horizontal:
            ax.barh(pos,values,width,color=color, label=label)
        else:
            ax.bar(pos,values,width,color=color, label=label)
    if horizontal:
        ax.set_yticks(range(len(groups)),groups)
        ax.set_xlabel(ylabel)
        ax.axvline(0,color="#344054",lw=.7)
        ax.invert_yaxis()
    else:
        ax.set_xticks(range(len(groups)),groups,rotation=35 if len(groups)>6 else 0,
                      ha="right" if len(groups)>6 else "center")
        ax.set_ylabel(ylabel)
        ax.axhline(0,color="#344054",lw=.7)
    ax.set_title(title,loc="left",fontweight="bold")
    ax.grid(axis="x" if horizontal else "y",alpha=.22)
    ax.set_axisbelow(True)
    ax.spines[["top","right"]].set_visible(False)
    if len(series)>1:
        ax.legend(ncols=len(series),frameon=False,loc="upper center",bbox_to_anchor=(.5,1.18))
    fig.supxlabel(fill(caption, width=83),fontsize=9,color="#4c5861")
    fig.savefig(out / (name+".png"),dpi=150)
    plt.close(fig)


def generate(out):
    data = json.loads((out / "runs.json").read_text())
    rows = data["rows"]
    workloads = sorted({r["workload"] for r in rows})
    ref = {r["workload"]:r for r in rows if r["configuration"]==MAIN[0]}
    for r in rows:
        b = ref[r["workload"]]
        if (r["instructions"],r["conditional"]) != (b["instructions"],b["conditional"]):
            raise ValueError("unequal measurement intervals")
        r["reduction_pct"] = 100*(1-r["incorrect"]/b["incorrect"]) if b["incorrect"] else None
    write_csv(out/"comparison.csv",rows)
    by = {(r["configuration"],r["workload"]):r for r in rows}
    def values(name, key):
        return [by[name,w][key] for w in workloads]
    def avg(name, key):
        xs = [x for x in values(name,key) if x is not None]
        return mean(xs) if xs else None
    summaries = [dict(configuration=name,workloads=len(workloads),
                      mean_mpki=avg(name,"mpki"),mean_reduction_pct=avg(name,"reduction_pct"),
                      defined_reductions=sum(v is not None for v in values(name,"reduction_pct")),
                      promotions=sum(values(name,"promotions")),reversions=sum(values(name,"reversions")))
                 for name in data["configurations"]]
    write_csv(out/"summary.csv",summaries)
    labels = [NAMES.get(w,w) for w in workloads]
    roi = f"{data['warmup']:,} warm-up instructions. "
    roi += f"{data['measure']:,} measured per workload." if data["measure"] is not None else "Measurement continues to trace end."
    figure(out,"mpki","Conditional branch mispredictions","Mispredictions / 1,000 instructions",labels,
           [(k,values(k,"mpki")) for k in MAIN],roi)
    figure(out,"reduction","MPKI reduction relative to TAGE-SC-L","Reduction (%)",labels,
           [(k,values(k,"reduction_pct")) for k in MAIN[1:]],roi)
    figure(out,"storage","Modeled predictor capacity","Total capacity (KiB)",MAIN,
           [("Capacity",[values(k,"total_kib")[0] for k in MAIN])],
           "Includes the 64 KiB core. Backing-store budgets use the paper’s rounded estimates.")
    if "X adaptive uniform" in data["configurations"]:
        def sweep(file,title,names):
            figure(out,file,title,"Mean MPKI reduction vs TAGE-SC-L (%)",names,
                   [("Mean",[avg(k,"reduction_pct") for k in names])],
                   "Arithmetic mean of per-workload percentage changes. "+roi,True)
        sweep("ablation","Context adaptation and history selection",
              ["X fixed W2","X W2 short","X adaptive uniform","LLBP-X"])
        sweep("depth","Fixed-depth LLBP",["LLBP W2","LLBP","LLBP W64"])
        sweep("sensitivity","LLBP-X parameter sensitivity",
              ["CTT 4K","LLBP-X","CTT 8K","Hth 37","Hth 112","Hth 1444","Switch limit 3"])
    print(f"Generated tables and figures in {out}")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("results",type=Path)
    generate(p.parse_args().results)
