import h5py,glob,numpy as np
G={'Air 2S':'O3/Air2s_data/*/*.mat','Air 3S':'O4/air3s_data/*.mat','Mini 5 Pro':'O4+/mini5pro_data/*.mat'}
B='ext/r_dji-drone-ocusync-research/'
def load(f):
    s=h5py.File(f)['seg']; x=s['iq'][()].squeeze(); x=x['real']+1j*x['imag'] if x.dtype.names else x
    return x.astype(np.complex64),float(s['fs'][()].ravel()[0]),float(s['fc'][()].ravel()[0])
def files(k): return sorted(glob.glob(B+G[k]))
