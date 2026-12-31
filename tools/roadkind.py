#!/usr/bin/env python3
"""plugin/roadkind.bin from the 전국표준노드링크 (MOCT_LINK.shp/.shx/.dbf, its.go.kr, 2026-12-17; the copy used: github.com/mapsmithlab/durumap, release
nodelink-20261221, sha256 bd2f7423...). Three steps, run one after the other: read, choose, write. Format: see src/roadkind.h load() and step()."""
# ---- load
import numpy as np, struct, sys, pickle
Z='/tmp/nl/z/MOCT_LINK'
h=open(Z+'.dbf','rb').read(4096*2); n=struct.unpack('<I',h[4:8])[0]; hl,rl=struct.unpack('<HH',h[8:12]); F={}; o=1; i=32
while h[i]!=0x0d:
    nm=h[i:i+11].split(b'\0')[0].decode('cp949','replace'); L=h[i+16]; F[nm]=(o,L); o+=L; i+=32
print(n,rl,F)
d=np.memmap(Z+'.dbf',np.uint8,'r',offset=hl,shape=(n,rl))
col=lambda k:np.ascontiguousarray(d[:,F[k][0]:F[k][0]+F[k][1]]).view('S%d'%F[k][1]).ravel()
C={k:np.char.strip(col(k)) for k in ('ROAD_TYPE','ROAD_RANK','CONNECT','LANES','ROAD_USE','F_NODE','T_NODE') if k in F}
for k in ('ROAD_TYPE','ROAD_RANK','CONNECT','ROAD_USE','LANES'): print(k,dict(zip(*[x.tolist() for x in np.unique(C[k],return_counts=True)])))
C['ROAD_NAME']=col('ROAD_NAME')
shx=np.fromfile(Z+'.shx','>i4',offset=100).reshape(-1,2)
pickle.dump((C,shx),open('/tmp/nl/w/c.pkl','wb'))
b=open(Z+'.shp','rb').read(100); print('shp type',struct.unpack('<i',b[32:36]),struct.unpack('<4d',b[36:68]),len(shx))
# ---- pick
import numpy as np, pickle, struct, shapely, time
from pyproj import Transformer
C,shx=pickle.load(open('/tmp/nl/w/c.pkl','rb')); b=np.memmap('/tmp/nl/z/MOCT_LINK.shp',np.uint8,'r'); off=shx[:,0].astype(np.int64)*2
def poly(i):
    o=off[i]+8; npt=int(np.frombuffer(b[o+40:o+44],'<i4')[0]); np_=int(np.frombuffer(b[o+36:o+40],'<i4')[0]); s=o+44+4*np_
    return np.frombuffer(b[s:s+16*npt],'<f8').reshape(-1,2)
rt=C['ROAD_TYPE']; use=C['ROAD_USE']!=b'1'; con=C['CONNECT']==b'1'
k=np.zeros(len(rt),np.uint8); k[con]=4; k[rt==b'001']=1; k[rt==b'002']=2; k[rt==b'004']=3; k[~use]=0
S=np.flatnonzero(k); G={i:poly(i) for i in S}
L=np.array([np.hypot(*np.diff(G[i],axis=0).T).sum() for i in S])
for q in (1,2,3,4): v=L[k[S]==q]; print(q,len(v),'km',round(v.sum()/1000),'pct',np.percentile(v,[5,25,50,75,95]).round())
print('ramp ranks',np.unique(C['ROAD_RANK'][S[k[S]==4]],return_counts=True))
ls=[shapely.LineString(G[i]) for i in S]; T=shapely.STRtree(ls)
idx=off[:,None]+8+4+np.arange(32); box=np.frombuffer(np.ascontiguousarray(b[idx.ravel()]).tobytes(),'<f8').reshape(-1,4)
P=np.flatnonzero((k==0)&use); bx=shapely.box(box[P,0]-30,box[P,1]-30,box[P,2]+30,box[P,3]+30)
q,_=T.query(bx); P=P[np.unique(q)]; print('bbox near',len(P))
gp=[shapely.LineString(poly(i)) for i in P]; q,_=T.query(gp,predicate='dwithin',distance=30); u=np.unique(q); print('within 30 m',len(u))
pickle.dump((S,k[S],ls,P[u],[gp[j] for j in u],{n:C[n][np.r_[S,P[u]]] for n in ('F_NODE','T_NODE','LANES','ROAD_NAME','ROAD_RANK')}),open('/tmp/nl/w/pick.pkl','wb'))
# ---- an
import numpy as np,pickle,struct,collections
C,shx=pickle.load(open('/tmp/nl/w/c.pkl','rb')); b=np.memmap('/tmp/nl/z/MOCT_LINK.shp',np.uint8,'r'); off=shx[:,0].astype(np.int64)*2
rt=C['ROAD_TYPE']; con=C['CONNECT']==b'1'; use=C['ROAD_USE']!=b'1'
k=np.zeros(len(rt),np.uint8); k[con]=4; k[rt==b'001']=1; k[rt==b'002']=2; k[rt==b'004']=3
def poly(i):
    o=off[i]+8; npt=int(np.frombuffer(b[o+40:o+44],'<i4')[0]); np_=int(np.frombuffer(b[o+36:o+40],'<i4')[0]); s=o+44+4*np_
    return np.frombuffer(b[s:s+16*npt],'<f8').reshape(-1,2)
memo={}
def P(i):
    if i not in memo:
        p=poly(i); s=np.r_[0,np.cumsum(np.hypot(*np.diff(p,axis=0).T))]; memo[i]=(p,s)
    return memo[i]
def at(i,d):
    p,s=P(i); d=min(max(d,0),s[-1]); return np.array([np.interp(d,s,p[:,0]),np.interp(d,s,p[:,1])])
def L(i): return P(i)[1][-1]
F=collections.defaultdict(list);T=collections.defaultdict(list)
nf,nt=C['F_NODE'],C['T_NODE']; sp=np.flatnonzero((k>0)&use); N=set(nf[sp])|set(nt[sp])
for i in np.flatnonzero(use):
    if nf[i] in N: F[nf[i]].append(i)
    if nt[i] in N: T[nt[i]].append(i)
def ang(u,v): return np.degrees(np.arctan2(u[0]*v[1]-u[1]*v[0],u@v))   # + left
def turn(a,o,D=40):
    e=L(a); u=at(a,e)-at(a,e-25); n=at(o,0); v=at(o,min(D,L(o)))-n; return ang(u,v)
kn='일고지터램'
cnt=collections.Counter(); ex={}
for n in N:
    for a in T[n]:
        o=[x for x in F[n] if nt[x]!=nf[a] and abs(turn(a,x))<60]
        if not o: continue
        o.sort(key=lambda x:turn(a,x),reverse=True)   # left to right
        key=kn[k[a]]+'>'+'/'.join(kn[k[x]] for x in o)
        if set(key)<=set('일>/'): continue
        cnt[key]+=1; ex.setdefault(key,(n,a))
tot=sum(cnt.values()); print('갈래',tot,len(cnt))
for q,v in cnt.most_common(60): print(q,v)
m=collections.Counter()
for n in N:
    for x in F[n]:
        i=[a for a in T[n] if nf[a]!=nt[x] and abs(turn(a,x))<50]
        if len(i)>1 and any(k[a] or k[x] for a in i): m['+'.join(sorted(kn[k[a]] for a in i))+'>'+kn[k[x]]]+=1
print('합류',m.most_common(25))
pickle.dump((dict(F),dict(T)),open('/tmp/nl/w/ft.pkl','wb'))
# ---- build2
exec(open('/tmp/nl/w/an.py').read().split("def ang(")[0].replace("b=np.memmap","BB=np.memmap").replace("frombuffer(b[","frombuffer(BB["))
import shapely
from pyproj import Transformer
def ang(u,v): return np.degrees(np.arctan2(u[0]*v[1]-u[1]*v[0],u@v))
def turn(a,o,D=40):
    e=L(a); return ang(at(a,e)-at(a,e-25),at(o,min(D,L(o)))-at(o,0))
short=[i for i in np.flatnonzero(k==4) if L(i)<60 and not any(k[x]==4 for x in np.r_[F[nt[i]],T[nf[i]]].astype(int) if x!=i)]
k[short]=0
# all links by their nodes
u=np.flatnonzero(use); of=u[np.argsort(nf[u],kind='stable')]; sf=nf[of]; ot=u[np.argsort(nt[u],kind='stable')]; st=nt[ot]
def outs(n): return of[np.searchsorted(sf,n,'left'):np.searchsorted(sf,n,'right')]
def ins(n): return ot[np.searchsorted(st,n,'left'):np.searchsorted(st,n,'right')]
lanes=np.array([int(x or 1) for x in C['LANES']],np.int16)
PL,OV,UN,TU,RA=range(5)
E_UP,E_DOWN,E_BR,E_UIN,E_UOUT,E_TIN,E_TOUT,E_OFF,E_FORK,E_JOIN,E_IN=range(1,12)   # see roadkind.h
def fwd(a): return sorted([(turn(a,x),x) for x in outs(nt[a]) if nt[x]!=nf[a] and abs(turn(a,x))<60],reverse=True)
def main(a,o):
    if not o: return None
    def w(tx):
        t,x=tx; s=abs(t)
        if k[a]!=RA and k[x]==RA: s+=45
        if k[a]==PL and k[x] in(OV,UN,TU): s-=45
        if k[a] in(OV,UN,TU) and k[x]==k[a]: s-=30
        return s-3*min(int(lanes[x]),4)
    return min(o,key=w)
def event(a):   # (type, side of the other road: 0 none 1 right 2 left), the way on
    o=fwd(a); m=main(a,o)
    if m is None: return 0,0,None
    x=m[1]; oth=[q for q in o if q[1]!=x and abs(q[0]-m[0])>4]; near=min(oth,key=lambda q:abs(q[0]-m[0])) if oth else None
    side=0 if not near else 1 if near[0]<m[0] else 2; A,X=k[a],k[x]
    if X==OV and A!=OV: return E_UP,side,x
    if A==OV and X!=OV and X!=RA: return E_DOWN,side,x
    if A==OV and near: return E_BR,side,x
    if X==UN and A!=UN: return E_UIN,side,x
    if A==UN and X!=UN: return E_UOUT,side,x
    if X==TU and A!=TU: return E_TIN,side,x
    if A==TU and X!=TU: return E_TOUT,side,x
    if A==RA and near and X==RA and k[near[1]]==RA: return E_FORK,side,x
    if near and (k[near[1]]==RA): return E_OFF,side,x
    if A==RA and near and X==RA: return E_OFF,side,x
    i=[b for b in ins(nf[x]) if b!=a and nf[b]!=nt[x] and abs(turn(b,x))<50]
    if i and (A==RA or X==RA or any(k[b] for b in i)):
        e=at(a,L(a)); d=at(a,L(a))-at(a,L(a)-25); b=max(i,key=lambda b:lanes[b]); r=at(b,L(b)-45)-at(a,L(a)-45); s=1 if d[0]*r[1]-d[1]*r[0]<0 else 2
        if A==RA and X!=RA: return E_JOIN,s,x
        if any(k[b] for b in i): return E_IN,s,x
    return 0,0,x
ev={};go={}
R=300.
cand=set(int(a) for n in N for a in ins(n))
for a in cand: t,s,x=event(a); go[a]=x; 
for a in cand:
    t,s,x=event(a)
    if t: ev[a]=(t,s,0.)
print('events',collections.Counter((v[0]) for v in ev.values()))
q=[(0.,a) for a in ev]; import heapq; heapq.heapify(q); best={}
while q:
    d,a=heapq.heappop(q)
    if a in best: continue
    if a in ev and d>0: continue
    best[a]=d
    if d+L(a)>=R: continue
    for b in ins(nf[a]):
        b=int(b)
        if b in best or b in ev or not use[b]: continue
        if b not in go: m=main(b,fwd(b)); go[b]=None if m is None else m[1]
        if go[b]==a: heapq.heappush(q,(d+L(a),b))
def nxt(a):
    d=0.; b=a
    while b is not None and d<R:
        if b in ev: return ev[b][0],ev[b][1],d
        if b not in go: m=main(b,fwd(b)); go[b]=None if m is None else m[1]
        b=go[b]; d+=L(b) if b is not None else 0
    return 0,0,0.
sp=np.flatnonzero((k>0)&use); T3=shapely.STRtree([shapely.LineString(P(i)[0]) for i in sp])
S_,kS,ls,Pi,gp,A_=pickle.load(open('/tmp/nl/w/pick.pkl','rb'))
iv=collections.defaultdict(list)
for i in sp: iv[int(i)].append((0.,L(i)))
for i,g in zip(Pi,gp):
    near=T3.query(g,predicate='dwithin',distance=30)
    if not len(near): continue
    c=g.intersection(shapely.unary_union([T3.geometries[j] for j in near]).buffer(60,quad_segs=3))
    for x in ([c] if c.geom_type=='LineString' else getattr(c,'geoms',[])):
        if x.geom_type=='LineString' and x.length>8:
            a,b_=g.project(shapely.Point(x.coords[0])),g.project(shapely.Point(x.coords[-1])); iv[int(i)].append((min(a,b_),max(a,b_)))
for a,d in best.items(): iv[a].append((max(0.,L(a)-(R-d)),L(a)))
for i in short: iv[int(i)].append((0.,L(i)))
tr=Transformer.from_crs('+proj=tmerc +lat_0=38 +lon_0=127 +k=1 +x_0=200000 +y_0=600000 +ellps=GRS80 +units=m','+proj=longlat +ellps=GRS80',always_xy=True)
U=131072; rec=[]
for n_,(i,v) in enumerate(sorted(iv.items())):
    v.sort(); w=[list(v[0])]
    for a,b_ in v[1:]:
        if a<=w[-1][1]+25: w[-1][1]=max(w[-1][1],b_)
        else: w.append([a,b_])
    p,s=P(i); t,sd,d=nxt(i)
    for a,b_ in w:
        if b_-a<6: continue
        m=(s>a)&(s<b_); x=shapely.LineString(np.r_[[at(i,a)],p[m],[at(i,b_)]]).simplify(1.3); pp=np.array(x.coords); qq=[pp[0]]
        for y,z in zip(pp,pp[1:]):
            c=int(np.hypot(*(z-y))//75)+1; qq+=[y+(z-y)*j/c for j in range(1,c+1)]
        qq=np.array(qq); lo,la=tr.transform(qq[:,0],qq[:,1]); uu=np.round(np.c_[lo,la]*U).astype(int); uu=uu[np.r_[True,(np.diff(uu,axis=0)!=0).any(1)]]
        rest=s[-1]-b_+d
        if len(uu)>1: rec.append((n_,int(k[i]),(a<1)|(b_>s[-1]-1)<<1,uu,t if rest<R else 0,sd,rest,qq))
link=[i for i,_ in sorted(iv.items())]; print('records',len(rec),'links',len(link),collections.Counter(r[1] for r in rec))
tiles=collections.defaultdict(list); M=80
for i,kk,f,u,t,sd,rest,qq in rec:
    seglen=np.hypot(np.diff(u[:,0])*.68,np.diff(u[:,1])*.849); left=np.r_[np.cumsum(seglen[::-1])[::-1],0]
    for tx in range((u[:,0].min()-M)>>11,((u[:,0].max()+M)>>11)+1):
        for ty in range((u[:,1].min()-M)>>11,((u[:,1].max()+M)>>11)+1):
            v=u-np.array([tx<<11,ty<<11]); seg=[(max(v[j,0],v[j+1,0])>=-M and min(v[j,0],v[j+1,0])<2048+M and max(v[j,1],v[j+1,1])>=-M and min(v[j,1],v[j+1,1])<2048+M) for j in range(len(v)-1)]
            j=0
            while j<len(seg):
                if not seg[j]: j+=1; continue
                e=j
                while e<len(seg) and seg[e] and e-j<250: e+=1
                w=v[j:e+1]; fl=(f&1 if j==0 else 0)|(f&2 if e==len(seg) else 0); far=int((rest+left[e])/2); t_=t if far<=250 else 0
                b_=struct.pack('<BBHBBBhh',kk|fl<<3|sd<<5,len(w),i&0xffff,i>>16,t_,min(far,255),*map(int,w[0]))+np.diff(w,axis=0).astype(np.int8).tobytes()
                assert abs(np.diff(w,axis=0)).max()<128; tiles[ty<<16|tx].append(b_); j=e
keys=sorted(tiles); body=[b''.join(tiles[x]) for x in keys]; o=8+8*(len(keys)+1); idx=b''
for x,b_ in zip(keys,body): idx+=struct.pack('<II',x,o); o+=len(b_)
idx+=struct.pack('<II',0xffffffff,o)
open('plugin/roadkind.bin','wb').write(b'RKD2'+struct.pack('<I',len(keys))+idx+b''.join(body))
print('tiles',len(keys),'max',max(map(len,body)),'bytes',o)
names=[C['ROAD_NAME'][i].decode('cp949','replace').strip() for i in link]
pickle.dump((link,names,k,ev,go,{i:1 for i in best}),open('/tmp/nl/w/b2.pkl','wb'))
