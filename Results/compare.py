import csv, sys, glob
def load(f):
    t={}
    for r in csv.DictReader(open(f)):
        t[(r['section'],int(round(float(r['speed_kmh']))),r['damper_on'])]=float(r['rms_ms2'])
    return t
files=sorted(glob.glob('sweep_*.csv'))
data={f:load(f) for f in files}
labels={f:next(csv.DictReader(open(f)))['label'] for f in files}
keys=sorted({(s,v) for t in data.values() for (s,v,m) in t if s!='Calibration'})
print('section       speed |'+'|'.join(f' {labels[f][:16]:>16s} OFF   ON    chg ' for f in files))
for s,v in keys:
    line=f'{s:12s} {v:3d}  |'
    for f in files:
        t=data[f]; o=t.get((s,v,'0')); n=t.get((s,v,'1'))
        line+= f' {o:6.3f} {n:6.3f} {((n-o)/o*100):+6.1f}% |' if o and n else '      -      -       - |'
    print(line)
# run-to-run noise: OFF vs OFF and ON vs ON between first two files
if len(files)>=2:
    a,b=data[files[0]],data[files[1]]
    d=[abs(b[k]-a[k])/a[k]*100 for k in a if k in b and a[k]>0.2]
    print('baseline repeat: mean |diff| %.1f%%  max %.1f%%  (n=%d)'%(sum(d)/len(d),max(d),len(d)))
