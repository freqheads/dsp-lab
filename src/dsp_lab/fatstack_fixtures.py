"""Frozen fatstack v1 fixtures; changing these samples requires a new profile."""
import itertools
from pathlib import Path
import numpy as np
from scipy import signal
from scipy.io import wavfile

SR=44100
PROBE_NAMES=tuple(f"sine_{hz}_{db}" for hz in (100,997,5000,10000)
                 for db in (-30,-18,-6,-1))+("sweep","steps","noise")

def probe(name):
    """Return one original deterministic stereo fixture; never write test audio."""
    if name not in PROBE_NAMES: raise ValueError("Unknown probe: "+name)
    t=np.arange(3*SR)/SR
    fade=np.minimum(1,np.minimum(t/.02,(3-t)/.02))
    if name.startswith("sine_"):
        _,hz,level=name.split("_")
        x=10**(int(level)/20)*np.sin(2*np.pi*int(hz)*t)*fade
        return np.column_stack((x,x)).astype(np.float32)
    if name=="sweep":
        x=.25*signal.chirp(t,20,t[-1],20000,method="logarithmic")*fade
        return np.column_stack((x,x)).astype(np.float32)
    if name=="steps":
        x=np.sin(2*np.pi*997*t)*np.where((t%1)<.5,.05,.8)*fade
        return np.column_stack((x,x*.5)).astype(np.float32)
    return (np.random.default_rng(42).normal(0,.12,(len(t),2))*fade[:,None]).astype(np.float32)

def generate(out,names=PROBE_NAMES):
    out.mkdir(parents=True,exist_ok=True)
    for name in names: wavfile.write(out/(name+".wav"),SR,probe(name))
    print(f"Wrote {len(names)} probes to {out}")
