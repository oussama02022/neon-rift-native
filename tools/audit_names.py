import re,os,glob,subprocess,sys
Z='/tmp/claude-0/-home-claude/0bf3e501-3489-579d-a61c-abdfffbdf43e/scratchpad/zip/js'
R='/home/claude/neon-rift-native/app/src/main'
corpus=''
for f in glob.glob(R+'/**/*',recursive=True):
    if os.path.isfile(f) and f.endswith(('.cpp','.h','.kt','.xml')):
        corpus+=open(f,errors='ignore').read()+'\n'
corpus_l=corpus.lower()
skip=re.compile(r'(i18n|I18n)')
rows=[]
for f in sorted(glob.glob(Z+'/**/*.js',recursive=True)):
    rel=os.path.relpath(f,Z)
    if skip.search(rel): continue
    s=open(f,errors='ignore').read()
    ids=set(re.findall(r'(?:function\s+|const\s+|let\s+|var\s+|^\s*(?:async\s+)?)([A-Za-z_][A-Za-z0-9_]{5,})\s*(?:\(|=)',s,re.M))
    ids|=set(re.findall(r"'([a-z_]{6,})'",s))
    ids={i for i in ids if i.lower() not in ('return','function','constant','undefined','length','innerhtml','textcontent','classlist','addeventlistener','document','window')}
    if not ids: rows.append((rel,0,0,[])); continue
    miss=[i for i in sorted(ids) if i.lower() not in corpus_l and i.lower().replace('_','') not in corpus_l.replace('_','')]
    rows.append((rel,len(ids),len(ids)-len(miss),miss))
out=[]
for rel,n,h,m in rows:
    pct=int(100*h/n) if n else 100
    out.append((pct,rel,n,h,m))
out.sort()
for pct,rel,n,h,m in out: print(f"{pct:3d}% {rel} ({h}/{n}) missing: {', '.join(m[:8])}")
