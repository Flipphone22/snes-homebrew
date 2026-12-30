. build/rc0/env.sh; W=$RC/web; cp build/rc0/web/{jobs,shim}.py $W/; cd $W; TREE=$W/tree HOME=$W/home python3 -c "
import jobs, json; json.dump({n: [q[0], q[2]] for n, q in jobs.JOBS.items()}, open('/path/to/sm64/build/rc0/web/pack/plan.json','w')); print(len(jobs.JOBS), 'jobs')"
