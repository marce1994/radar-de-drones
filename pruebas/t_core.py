import ctypes as C,numpy as np; from PIL import Image
K=C.CDLL('./libcore.so'); K.a_draw.restype=C.POINTER(C.c_uint16); K.a_snr.restype=C.c_float
rng=np.random.default_rng(4); ok=0
def crc(b):   # el CRC-16 de los cuadros de DJI
    c=0x3692
    for x in b:
        c^=x
        for _ in range(8): c=c>>1^0x8408 if c&1 else c>>1
    return b+c.to_bytes(2,'little')
def block(i): return crc(bytes([0x58,0x10])+b'INFP'+i.to_bytes(4,'big')+rng.bytes(79))   # 88 + 3 bytes, como los manda la C5
def frame(i): return block(i).hex()+'\r'
def det(i,s,st=0): return 'DET {"t_us":1,"ch_mhz":2414.5,"timed":1,"status":%d,"id4":"%08x","snr_db":%.1f}'%(st,i,s)
def L_(l,t): K.a_line(l.encode(),t); K.a_tick(t)
def shot(n,t): a=np.ctypeslib.as_array(K.a_draw(t),(240,240)); im=np.dstack([(a>>11)*255//31,(a>>5&63)*255//63,(a&31)*255//31]).astype(np.uint8); Image.fromarray(im).save(f'scr_{n}.png')
def T_(name,c):
    global ok; assert c,name; ok+=1; print('ok',name)
K.a_init(); T_('sin radio al inicio',not K.a_ok(30000)); shot('sinradio',30000)
L_('STAT {"t_s":1}',1000); T_('radio viva, nada',K.a_ok(2000) and K.a_n()==0 and not K.a_pres()); shot('nada',2000)
L_('PRES {"ch_mhz":2444,"n":3,"hit":1,"rho":300}',3000); T_('un solo golpe no avisa',not K.a_pres() and K.a_beep()==0)
L_('PRES {"ch_mhz":2459,"n":3,"hit":2,"rho":300}',4000); T_('dos golpes tampoco',not K.a_pres() and K.a_beep()==0)
L_('PRES {"ch_mhz":2414,"n":3,"hit":1,"rho":300}',4500); T_('tres golpes en 6 s avisan, 1 pitido',K.a_pres() and K.a_beep()==1); shot('presencia',4600)
L_(frame(0xa1b2c3d4),5000); L_(det(0xa1b2c3d4,20),5001); T_('1 drone con ID',K.a_n()==1 and K.a_beep()==1); [L_(det(0xa1b2c3d4,22),5000+k) for k in range(8)]; shot('uno',5100)
L_(frame(0xa1b2c3d4),5640); T_('mismo ID no duplica ni pita',K.a_n()==1 and K.a_beep()==0)
L_(frame(0x99),6000); L_(det(0x99,6),6001); T_('2 drones',K.a_n()==2 and K.a_beep()==1); shot('dos',6100)
L_(frame(0x77)[:100],6100); L_('basura \x01\x02',6100); L_(det(0x55,9,4),6200); T_('linea cortada, ruido y CRC malo se ignoran',K.a_n()==2)
for i in range(9): L_(frame(1000+i),6300+i)
T_('tope de 4',K.a_n()==4); K.a_tick(40000); T_('se van a los 20 s',K.a_n()==0 and not K.a_pres()); T_('radio muda',not K.a_ok(40000))
def rmc(lat,lon):
    f=lambda v,w: '%0*d%07.4f'%(w,int(v),(v-int(v))*60); s='GPRMC,120000.00,A,%s,S,%s,W,60.0,0.0,281226,,,A'%(f(lat,2),f(lon,3)); c=0
    for x in s.encode(): c^=x
    return ('$%s*%02X'%(s,c)).encode()
K.a_init(); T_('GPS checksum malo',not K.a_nmea(rmc(36,58.5)[:-1]+b'?')); f=0
for k in range(0,360):
    t=1000+k*1000; assert K.a_nmea(rmc(35.7+k*27/111000,58.5)); L_(frame(5),t); f=f or (K.a_follow() and k)
T_('te sigue recien a los 5 min y 3 km (s=%d)'%f,300<=f<=302 and K.a_beep()==3); shot('sigue',361000)
K.a_init(); [K.a_nmea(rmc(35.7,58.5)) or 1 for _ in range(1)]; [L_(frame(5),1000+k*1000) for k in range(400)]; T_('quieto no es seguimiento',not K.a_follow())
K.a_init(); [L_('PRES {"n":4,"hit":1,"rho":300}',1000+k*3500) for k in range(6)]; T_('golpes separados no avisan',not K.a_pres())
K.a_init(); K.a_btn(0); L_(frame(5),1000); T_('silenciado no pita',K.a_beep()==0 and K.a_muted()); K.a_tick(600001); T_('el silencio vence solo',not K.a_muted())
# real frame of an older model (Mini 2) decoded above: any 0x58 0x10 without INFP gets a stable id
b=bytearray(block(1)); b[2:6]=b'\1\2\3\4'; K.a_init()
for k in 0,9: b[6]=k; L_(crc(bytes(b[:-2])).hex(),1+700*k); L_(det(k<<24|1,15),2+700*k) # el byte 6 no es del número de serie: cambia
T_('modelo viejo: un solo drone',K.a_n()==1)
# fuzz
for _ in range(20000): K.a_line(bytes(rng.integers(1,256,int(rng.integers(0,300)),dtype=np.uint8)),5); K.a_nmea(bytes(rng.integers(1,256,60,dtype=np.uint8)))
T_('20.000 lineas basura sin romperse',True); print(ok,'pruebas ok')
ims=[Image.open(f'scr_{n}.png') for n in('nada','presencia','uno','dos','sigue','sinradio')]; s=Image.new('RGB',(6*245,240),'white'); [s.paste(i,(k*245,0)) for k,i in enumerate(ims)]; s.save('scr.png')
