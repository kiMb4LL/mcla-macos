#!/usr/bin/env python3
"""Summarize native telemetry; frame IDs join CPU, GPU and presentation rows."""
import argparse,csv,json,statistics,re
from pathlib import Path

def rows(path):
    if not path.exists():return []
    with path.open() as stream:
        return [r for r in csv.DictReader(stream) if None not in r and None not in r.values()]
def stats(values):
    values=sorted(values)
    if not values:return None
    def percentile(p):return values[round((len(values)-1)*p)]
    return dict(n=len(values),mean=statistics.mean(values),median=statistics.median(values),p95=percentile(.95),p99=percentile(.99),max=max(values))
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('run',type=Path)
parser.add_argument('--warmup',type=float,default=30)
args=parser.parse_args();root=args.run
cpu=rows(root/'cpu.csv');gpu={r['frame']:r for r in rows(root/'gpu.csv')};shown={r['frame']:r for r in rows(root/'present.csv')}
warm=[r for r in cpu if float(r['seconds'])>=args.warmup]
summary={'run':str(root.resolve()),'warmup_seconds':args.warmup,'all_frames':len(cpu),'warm_frames':len(warm)}
summary['dimensions']=sorted(set((int(r['scene_width']),int(r['scene_height']),int(r['output_width']),int(r['output_height'])) for r in warm))
summary['cpu']={key:stats([float(r[key]) for r in warm if float(r[key])>=0]) for key in ['renderer_ms','native_draw_ms','present_ms','drawable_wait_ms','slot_wait_ms','pacing_ms','thread_wall_ms','thread_cpu_ms','draws','upload_bytes']}
summary['gpu']={key:stats([float(gpu[r['frame']][key]) for r in warm if r['frame'] in gpu and float(gpu[r['frame']][key])>=0]) for key in ['gpu_ms','commit_to_gpu_ms','driver_ms']}
summary['gpu_errors']=max((int(r['gpu_errors']) for r in cpu),default=0)
summary['failed_draws_total']=max((int(r['failed_total']) for r in cpu),default=0)
for label,records,column in [('cpu_submission',warm,'seconds'),('gpu_completion',[gpu[r['frame']] for r in warm if r['frame'] in gpu],'seconds'),('display',[shown[r['frame']] for r in warm if r['frame'] in shown],'drawable_presented_time')]:
    times=[float(r[column]) for r in records];intervals=[(b-a)*1000 for a,b in zip(times,times[1:]) if b>a]
    summary[label]={'fps':(len(times)-1)/(times[-1]-times[0]) if len(times)>1 and times[-1]>times[0] else None,'frame_ms':stats(intervals),'frames_over_50ms':sum(v>50 for v in intervals)}
compilation=rows(root/'compilation.csv')
summary['compilation']={kind:stats([float(r['milliseconds']) for r in compilation if r['kind']==kind]) for kind in sorted(set(r['kind'] for r in compilation))}
if not (root/'metadata.json').exists():
    summary['display']['frame_ms']=None
    summary['display']['frames_over_50ms']=None
    summary['display']['precision_note']='Early telemetry rounded absolute presented timestamps; aggregate FPS is approximate, display jitter statistics are unavailable.'
log=(root/'run.log').read_text(errors='replace') if (root/'run.log').exists() else ''
summary['missing_shader_variants']=sorted(set(re.findall(r'native shader missing stage=(vs|ps) hash=([A-F0-9]+)',log)))
summary['compilation_after_warmup']=sum(float(r['seconds'])>=args.warmup for r in compilation)
summary['first_gpu_completion_seconds']=float(next(iter(gpu.values()))['seconds']) if gpu else None
summary['first_frame_above_3000_draws_seconds']=next((float(r['seconds']) for r in cpu if int(r['draws'])>3000),None)
(root/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
