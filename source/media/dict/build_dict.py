# Makes dict.dat, the small dictionary of the console, from Open English WordNet (WNDB files) and the CMU Pronouncing Dictionary
# python build_dict.py <folder with data.noun …> <cmudict.dict> <dict.dat>
import sys,re,zlib,struct,collections,os
D,CMU,OUT=sys.argv[1:4]; H=os.path.dirname(os.path.abspath(__file__))
rd=lambda p:open(p,encoding='utf8',newline='\n').read().split('\n')
key=lambda w:''.join(chr(ord(c)+32) if 'A'<=c<='Z' else c for c in w).encode()
syn={}; form=collections.defaultdict(collections.Counter)
clean=lambda w:re.sub(r'\((a|p|ip)\)$','',w).replace('_',' ')
for p,c in(('noun','n'),('verb','v'),('adj','a'),('adv','r')):
    for l in rd(D+'/data.'+p):
        if not l or l[0]==' ': continue
        a,g=l.rstrip().split(' | ',1); f=a.split(' '); n=int(f[3],16); ws=[clean(f[4+2*i]) for i in range(n)]; k=4+2*n; m=int(f[k]); pt=[f[k+1+4*i:k+5+4*i] for i in range(m)]
        ex=re.findall(r'; ("[^"]*"(?: *[-–—][^;"]*)?)',g); d=g.split('; "')[0].strip() if ex else g.strip()
        ex=[re.sub(r'\s+',' ',x.strip().strip('"').strip()) for x in ex]
        syn[c+f[0]]=(c,ws,pt,d,[x for x in ex if x][:3])
        for w in ws: form[key(w)][w]+=1
sat={}                                             # number of times each sense was met in real texts
for l in rd(D+'/index.sense'):
    f=l.split(' ')
    if len(f)<4: continue
    w,k=f[0].split('%'); c='nvara'[int(k[0])-1]; sat[clean(w).lower(),c+f[1]]=int(f[3])
sen=collections.defaultdict(list)                  # word -> [(pos, uses, [synsets])]
for p,c in(('noun','n'),('verb','v'),('adj','a'),('adv','r')):
    for l in rd(D+'/index.'+p):
        if not l or l[0]==' ': continue
        f=l.split(); w=clean(f[0]); n=int(f[2]); ids=[c+x for x in f[-n:]]; ids=[i for i in ids if i in syn]
        sen[key(w)].append((c,sum(sat.get((w.lower(),i),0) for i in ids),ids))
own={}
for i,l in enumerate(open(H+'/small_words.txt',encoding='utf8').read().strip().split('\n')):
    w,pos,d,e=l.split('|'); s='x%d'%i; syn[s]=(pos,[w],[],d,[x.strip() for x in e.split(';') if x.strip()]); own[key(w)]=(w,s); form[key(w)][w]+=99
words=sorted(set(sen)|set(own)); num={w:i for i,w in enumerate(words)}; show=[]
for w in words:                                    # Capital only where every meaning has it
    c=form[w]; low=[x for x in c if key(x)==x.encode()]; show.append(low[0] if low else c.most_common(1)[0][0] if c else w.decode())
order={}; ent=bytearray()
def vi(o,n):
    while n>127: o.append(n&127|128); n>>=7
    o.append(n)
for w in words:
    L=[own[w][1]] if w in own else []
    for c,u,ids in sorted(sen.get(w,[]),key=lambda t:-t[1]): L+=ids
    vi(ent,len(L))
    for s in L:
        if s not in order: order[s]=len(order); vi(ent,0)
        else: vi(ent,len(order)-order[s])
# pronunciation: one letter for each sound, stress marks before the syllable
PH=dict(zip('AA AE AH AO AW AY B CH D DH EH ER EY F G HH IH IY JH K L M N NG OW OY P R S SH T TH UH UW V W Y Z ZH'.split(),'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklm')); VOW=set('AA AE AH AO AW AY EH ER EY IH IY OW OY UH UW'.split())
ONS={'B L','B R','CH','D R','F L','F R','G L','G R','K L','K R','K W','K Y','P L','P R','P Y','B Y','F Y','M Y','HH Y','V Y','S K','S L','S M','S N','S P','S T','S W','S P L','S P R','S T R','S K R','S K W','S K Y','S P Y','SH R','T R','T W','D W','TH R','G W'}
pr={}
for l in rd(CMU):
    f=l.split('#')[0].split()
    if len(f)<2 or '(' in f[0]: continue
    k=key(f[0]); 
    if k not in num: continue
    ph=[x.rstrip('012') for x in f[1:]]; st=[x[-1] if x[-1].isdigit() else '' for x in f[1:]]; v=[i for i,x in enumerate(ph) if x in VOW]; mark={}
    for j,i in enumerate(v):
        if st[i] in '12' and len(v)>1:
            b=i; lo=v[j-1]+1 if j else 0
            while b>lo and (b-1==i-1 or ' '.join(ph[b-1:i]) in ONS) and ph[b-1]!='NG': b-=1
            if not j: b=0
            mark[b]=st[i]
    o=''.join({'1':"'",'2':','}.get(mark.get(i),'')+(('n' if x=='AH' and st[i]=='0' else 'o' if x=='ER' and st[i]=='0' else PH[x])) for i,x in enumerate(ph)); pr[k]=o
wb=b'\0'.join(x.encode() for x in show)+b'\0'; pb=b'\0'.join(pr.get(w,'').encode() for w in words)+b'\0'
ids=sorted(order,key=order.get); blk=[]; cur=bytearray(); at=[]
def rec(s):
    c,ws,pt,d,ex=syn[s]; o=bytearray(); o+=(c if s[0]!='x' else 'x'+c).encode()+b'\0'
    W=[]; [W.append(num[key(w)]) for w in ws if key(w) in num and num[key(w)] not in W]; vi(o,len(W)); [vi(o,x) for x in W]
    an=[]
    for t in pt:
        if t[0]=='!' and t[2].replace('s','a')+t[1] in syn:
            q=syn[t[2].replace('s','a')+t[1]]; z=int(t[3][2:],16); x=num.get(key(q[1][z-1] if z else q[1][0]))
            if x is not None and x not in an: an.append(x)
    vi(o,len(an)); [vi(o,x) for x in an]
    hy=[t for t in pt if t[0] in('@','@i') and t[2]+t[1] in syn]; h=num.get(key(syn[hy[0][2]+hy[0][1]][1][0])) if hy else None; vi(o,0 if h is None else h+1)
    return o+d.encode()+b'\0'+'\n'.join(ex).encode()+b'\0'
for s in ids:
    if len(cur)>60000: blk.append(bytes(cur)); cur=bytearray()
    at.append((len(blk),len(cur))); cur+=rec(s)
blk.append(bytes(cur)); z=lambda b:zlib.compress(b,9)
exc=[]
for p in('noun','verb','adj','adv'):
    for l in rd(D+'/%s.exc'%p):
        f=l.split()
        if len(f)>1 and '_' not in l and key(f[1]) in num and f[0]!=f[1]: exc.append((key(f[0]),key(f[1])))
xb=b''.join(a+b'\0'+b+b'\0' for a,b in sorted(set(exc)))
first=[0]*(len(blk)+1)
for b,_ in at: first[b+1]+=1
for i in range(len(blk)): first[i+1]+=first[i]
sec=[wb,bytes(ent),pb,xb]; zs=[z(x) for x in sec]; zb=[z(b) for b in blk]
o=bytearray(b'TFD1')+struct.pack('<IIII',len(words),len(ids),len(blk),len(exc and sorted(set(exc))))
for r,c in zip(sec,zs): o+=struct.pack('<II',len(r),len(c))
for i,(r,c) in enumerate(zip(blk,zb)): o+=struct.pack('<III',first[i],len(r),len(c))
for c in zs+zb: o+=c
open(OUT,'wb').write(o); print(len(words),'words',len(ids),'meanings',len(pr),'with sound',len(blk),'blocks',[len(x) for x in zs],sum(map(len,zb)),'file',len(o))
for w in('hello','dictionary','running','bank','computer','about','strength','the'): print(w,pr.get(w.encode()))
