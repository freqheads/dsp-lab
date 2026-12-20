"""Legacy 44.1 kHz aligned residual/harmonic report, with explicit alignment."""
from pathlib import Path
import numpy as np
from scipy import signal
SR = 44100

def rms(x): return float(np.sqrt(np.mean(x*x)))

def db(x): return float(20*np.log10(max(x,1e-12)))

def align(a,b,maxlag=2048):
    c=signal.correlate(a[:,0],b[:,0],method="fft")
    lags=signal.correlation_lags(len(a),len(b))
    valid=np.abs(lags)<=maxlag
    lag=int(lags[valid][np.argmax(c[valid])])
    a=a[max(lag,0):]; b=b[max(-lag,0):]
    n=min(len(a),len(b))
    return a[:n],b[:n],lag

def harmonics(x,hz):
    x=x[SR//2:SR*2,0]
    if len(x)<SR: return []
    t=np.arange(len(x))/SR; w=np.hanning(len(x))
    return [db(2*abs(np.sum(x*w*np.exp(-2j*np.pi*hz*k*t)))/w.sum()) for k in range(1,min(10,int((SR/2-1)//hz))+1)]

def comparison_row(name,reference,candidate):
    # Match the original float32-WAV roundtrip, without writing either render.
    a,b,lag=align(np.asarray(reference,dtype=float),np.asarray(candidate,dtype=float))
    if len(a)<SR: raise ValueError("Render too short")
    row=dict(file=name,lag_samples=lag,reference_rms_db=db(rms(a)),candidate_rms_db=db(rms(b)),reference_peak_db=db(np.max(abs(a))),candidate_peak_db=db(np.max(abs(b))),residual_db=db(rms(a-b)),relative_residual_db=db(rms(a-b)/max(rms(a),1e-12)))
    if Path(name).stem.startswith("sine_"):
        hz=int(Path(name).stem.split("_")[1]); row["reference_harmonics_db"]=harmonics(a,hz); row["candidate_harmonics_db"]=harmonics(b,hz)
    return row
