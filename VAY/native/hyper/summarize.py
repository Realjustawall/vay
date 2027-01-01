import csv,statistics as st,random,json,sys
def compare(path):
    samples={k:{} for k in ['blood','c','vay','rust']}
    with open(path) as f:
        for row in csv.DictReader(f):
            times=samples[row['language']]
            t=int(row['trial'])
            assert t not in times
            times[t]=int(row['ns'])/1e6
    assert all(sorted(t)==list(range(31)) for t in samples.values())
    rng=random.Random(57231)
    out={}
    for language,times in samples.items():
        a=[times[i] for i in range(1,31)]
        diff=[100*(times[i]-samples['vay'][i])/times[i] for i in range(1,31)]
        ci=sorted(st.median(rng.choices(diff,k=30)) for _ in range(5000))
        out[language]=dict(median=st.median(a),p95=sorted(a)[28],p99=max(a),stddev=st.stdev(a),
                           first=times[0],vay_relative_percent=st.median(diff),ci95=[ci[125],ci[4874]])
    return out
print(json.dumps([compare(file) for file in sys.argv[1:]],indent=2))
