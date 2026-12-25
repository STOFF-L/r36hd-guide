import sys
V=sys.argv[1]
import re,os,subprocess,sys,concurrent.futures as cf
S=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); F=S+'/../dl/ffmpeg'; B=S+'/b'+V; Z=S+'/../tools/zig/ziglang/zig.exe'
os.makedirs(B+'/libavutil',exist_ok=True); open(B+'/libavutil/ffversion.h','w').write('#define FFMPEG_VERSION "4.4"\n')
h=open(B+'/config.h').read(); open(B+'/config.h','w').write(h.replace('#define HAVE_SYSCTL 1','#define HAVE_SYSCTL 0'))
C={}
for l in open(B+'/ffbuild/config.mak',errors='replace'):
    m=re.match(r'(!?)(\w+)=yes',l)
    if m and not m[1]: C[m[2]]=1
def mk(p,sub=''):
    r=[]
    if not os.path.exists(p): return r
    for l in open(p).read().replace('\\\n',' ').splitlines():
        l=l.split('#')[0]; m=re.match(r'\s*(?:OBJS)(?:-(\$\((\w+)\)|yes))?\s*(?:\+=|=|:=)\s*(.*)',l)
        if not m: continue
        if m[2] and not C.get(m[2]): continue
        for t in m[3].split():
            k=re.match(r'\$\(if \$\((\w+)\),',t)
            if t.endswith('.o'): r.append(t[:-2])
    return r
js=[]
for lib in('avutil','avcodec','avformat','swscale','swresample'):
    d='lib'+lib; o=mk(f'{F}/{d}/Makefile')+mk(f'{F}/{d}/mips/Makefile')
    for x in sorted(set(o)):
        if os.path.exists(f'{F}/{d}/{x}.c'): js.append((d,x))
        elif os.path.exists(f'{F}/{d}/{x}.S'): pass
        else: print('no source',d,x)
os.makedirs(S+'/p'+V,exist_ok=True)
def cc(j):
    d,x=j; o=f'{S}/p{V}/{d}_{x.replace("/","_")}.o'
    if os.path.exists(o): return j,0,'',o
    r=subprocess.run([Z,'cc','-target','mipsel-linux-gnueabihf.2.17','-mcpu=mips32r2','-std=c11','-Os' if 0 else '-O2','-w','-g0','-fvisibility=hidden','-fno-pie','-Xclang','-no-enable-noundef-analysis','-fno-sanitize=all','-fno-strict-aliasing','-ffunction-sections','-fdata-sections','-fno-math-errno','-fno-signed-zeros','-D_ISOC99_SOURCE','-D_FILE_OFFSET_BITS=64','-D_GNU_SOURCE','-DHAVE_AV_CONFIG_H','-DZLIB_CONST','-DBUILDING_'+d[3:],'-ffile-prefix-map='+S+'=.','-I'+B,'-I'+F,'-I'+F+'/compat/atomics/dummy' if 0 else '-I'+F,'-I'+S+'/../dl/mupdf/thirdparty/zlib','-c',f'{F}/{d}/{x}.c','-o',o],capture_output=True,text=True,errors='replace')
    return j,r.returncode,r.stderr,o
bad=0; ob=[]
with cf.ThreadPoolExecutor(max(2,((os.cpu_count() or 4)-2)//2)) as e:
    for j,rc,er,o in e.map(cc,js):
        ob.append(o)
        if rc: bad+=1; print('FAIL',j,[l for l in er.splitlines() if 'error' in l][:3])
print(len(js),'files',bad,'failed')
if not bad:
    open(S+'/p'+V+'/l.rsp','w').write('\n'.join('"%s"'%x for x in ob)); a=S+'/ff'+V+'.a'
    if os.path.exists(a): os.remove(a)
    print(subprocess.run([Z,'ar','rcs',a,'@'+S+'/p'+V+'/l.rsp'],capture_output=True,text=True).stderr, os.path.getsize(a))
