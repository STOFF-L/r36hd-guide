import os,re,sys,glob,subprocess,hashlib,concurrent.futures as cf
S=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); M=S+'/../dl/mupdf'; Z=S+'/../tools/zig/ziglang/zig.exe'; FF=S+'/../dl/ffmpeg'
T=['-target','mipsel-linux-gnueabihf.2.17','-mcpu=mips32r2']
CF=['-O2','-w','-g0','-fno-sanitize=all','-fno-strict-aliasing','-fvisibility=hidden','-ffunction-sections','-fdata-sections','-ffile-prefix-map='+S+'=.','-fno-pie']
OFF=['-DFZ_ENABLE_ICC=0','-DFZ_ENABLE_JS=0','-DFZ_ENABLE_BARCODE=0','-DFZ_ENABLE_BROTLI=0','-DFZ_ENABLE_OCR_OUTPUT=0','-DFZ_ENABLE_DOCX_OUTPUT=0','-DFZ_ENABLE_ODT_OUTPUT=0','-DFZ_ENABLE_OFFICE=0','-DTOFU_CJK','-DTOFU_HISTORIC','-DTOFU_SYMBOL','-DTOFU_EMOJI','-DTOFU_SIL','-DTOFU_NOTO']
V={}
for l in open(M+'/Makelists').read().replace('\\\n',' ').splitlines():
    m=re.match(r'(\w+)\s*[+:]?=\s*(.*)',l)
    if m: V.setdefault(m[1],[]).extend(m[2].split())
def ex(n): 
    r=[]
    for x in V.get(n,[]):
        k=re.fullmatch(r'\$\((\w+)\)',x)
        r+=ex(k[1]) if k else [x]
    return r
def fl(*n): return [('-I'+M+'/'+f[2:]) if f.startswith('-I') and len(f)>2 else f.replace('\\"','"') for x in n for f in ex(x)]
jobs=[]
def add(srcs,flags):
    for s in srcs: jobs.append((s if s[1:2]==':' else M+'/'+s,flags))
for lib in('FREETYPE','GUMBO','HARFBUZZ','LIBJPEG','OPENJPEG','JBIG2DEC','ZLIB'):
    add(ex(lib+'_SRC'),fl(lib+'_CFLAGS',lib+'_BUILD_CFLAGS'))
own=['-I'+M+'/include',*OFF,*fl('FREETYPE_CFLAGS','GUMBO_CFLAGS','HARFBUZZ_CFLAGS','LIBJPEG_CFLAGS','OPENJPEG_CFLAGS','JBIG2DEC_CFLAGS','ZLIB_CFLAGS')]
def g(d): return [os.path.relpath(p,M).replace('\\','/') for p in glob.glob(M+'/source/'+d+'/*.c')]
add([x for d in('fitz','pdf','xps','svg','cbz','html','reflow') for x in g(d)],own)
add([os.path.relpath(p,M).replace('\\','/') for p in glob.glob(M+'/generated/resources/fonts/urw/*.c')],own)
def obj(s): return S+'/obj/'+os.path.basename(s).rsplit('.',1)[0]+'_'+hashlib.md5(s.replace(S,'').encode()).hexdigest()[:6]+'.o'
def cc(j):
    s,f=j; o=obj(s)
    if os.path.exists(o) and os.path.getmtime(o)>max(os.path.getmtime(s),HD if '/media/src' in s.replace('\\','/') else 0): return s,0,'',o
    r=subprocess.run([Z,'c++' if s.endswith('.cc') else 'cc',*T,*CF,*f,'-c',s,'-o',o],capture_output=True,text=True,errors='replace'); return s,r.returncode,r.stderr,o
def run(js):
    ob=[];bad=0
    with cf.ThreadPoolExecutor(max(2,(os.cpu_count() or 4)-2)) as e:
        for s,rc,er,o in e.map(cc,js):
            ob.append(o)
            if rc: bad+=1; print('FAIL',s.split('/')[-1],'\n  ','\n   '.join(([l for l in er.splitlines() if 'error' in l] or er.splitlines()[-4:])[:12]))
    return ob,bad
HD=max([os.path.getmtime(h) for h in glob.glob(S+'/src/*.h')]+[0])
if __name__=='__main__':
    os.makedirs(S+'/obj',exist_ok=True)
    ob,bad=run(jobs); print(len(ob),'engine files',bad,'failed')
    if not bad:
        a=S+'/obj/engine.a'
        if not os.path.exists(a) or 'lib' in sys.argv:
            open(S+'/obj/e.rsp','w').write('\n'.join('"%s"'%x for x in ob)); 
            if os.path.exists(a): os.remove(a)
            print(subprocess.run([Z,'ar','rcs',a,'@'+S+'/obj/e.rsp'],capture_output=True,text=True).stderr)
        uf=[*own,'-I'+S+'/../ffb/b4','-I'+FF,'-I'+S+'/src','-I'+M+'/thirdparty/zlib','-D_FILE_OFFSET_BITS=64','-D_GNU_SOURCE']
        os.makedirs(S+'/out',exist_ok=True)
        r=subprocess.run([Z,'cc','-target','mipsel-linux-musleabihf','-mcpu=mips32r2','-static','-Os','-s','-w','-g0','-D_GNU_SOURCE','-ffile-prefix-map='+S+'=.','-Wl,--gc-sections','-I'+S+'/src',S+'/src/watch.c',S+'/src/icon.c',S+'/src/charge.c','-lm','-o',S+'/out/charge_watch'],capture_output=True,text=True); print('charge_watch',r.returncode,r.stderr[-900:],os.path.getsize(S+'/out/charge_watch') if not r.returncode else '')
        r=subprocess.run([Z,'cc',*T,'-Os','-s','-g0','-shared','-fPIC','-w','-ffile-prefix-map='+S+'=.','-Wl,-soname,back.so',S+'/src/back.c','-ldl','-o',S+'/out/back.so'],capture_output=True,text=True); print('back.so',r.returncode,r.stderr[-900:])
        r=subprocess.run([Z,'cc',*T,'-shared','-fPIC','-w','-Wl,-soname,libffplayer.so','-I'+S+'/src',S+'/src/stub.c','-o',S+'/out/libffplayer.so'],capture_output=True,text=True); print('stub',r.returncode,r.stderr[-600:])
        for name,src in(('media_player',['player','ui','av','snd']),('pdf_reader',['reader','ui']),('calculator',['calc','ui']),('file_manager',['files','ui']),('text_editor',['editor','ui']),('battery_care',['battery','ui']),('charging',['charging','ui']),('clock',['clock','ui']),('calendar',['calendar','ui']),('dictionary',['dict','ui'])):
            sr=[(S+'/src/'+x+'.c',uf) for x in src+['charge','alarm','calsys']]
            if not all(os.path.exists(x[0]) for x in sr): continue
            o,b=run(sr)
            if b: continue
            dl=[S+'/../ffb/ff4.a',a,S+'/out/libffplayer.so','-Wl,--allow-shlib-undefined'] if name=='media_player' else []
            r=subprocess.run([Z,'c++',*T,'-s','-no-pie','-Wl,--gc-sections','-Wl,--dynamic-linker=/lib/ld.so.1',*o,a,*dl,'-lpthread','-ldl','-lm','-lrt','-o',S+'/out/'+name],capture_output=True,text=True,errors='replace')
            subprocess.run([Z,'c++',*T,'-no-pie','-Wl,--gc-sections','-Wl,--dynamic-linker=/lib/ld.so.1',*o,a,*dl,'-lpthread','-ldl','-lm','-lrt','-o',S+'/out/'+name+'.sym'],capture_output=True)
            print(name,r.returncode,r.stderr[-2500:],os.path.getsize(S+'/out/'+name) if os.path.exists(S+'/out/'+name) else '')
