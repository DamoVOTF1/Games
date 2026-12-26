# Names of locals and parameters that hide a member of the class or of anything it is built on (Microsoft's C4458/C4457/C4456 - errors in Unreal).
import sys,glob,shlex,os,functools
import clang.cindex as C
so=sorted(glob.glob('/usr/lib/llvm*/lib/libclang-*.so*')+glob.glob('/usr/lib/llvm*/lib/libclang.so*'))
if so: C.Config.set_library_file(so[-1])
K=C.CursorKind
os.chdir('/home/claude/games/TheCollapse/Source/TheCollapse')
args=[a for a in shlex.split(open('/tmp/uht/%s.rsp'%sys.argv[1]).read()) if a not in('-c','-fsyntax-only')]+['-I.']
if so:
    import subprocess; args+=['-resource-dir',subprocess.check_output(['clang++','-print-resource-dir'],text=True).strip()]
@functools.lru_cache(None)
def fields(usr): return {}
F={}
def members(c):
    u=c.get_usr()
    if u in F: return F[u]
    F[u]={}
    r={}
    for d in c.get_children():
        if d.kind==K.CXX_BASE_SPECIFIER:
            b=d.type.get_canonical().get_declaration()
            if b.kind in(K.CLASS_DECL,K.STRUCT_DECL,K.CLASS_TEMPLATE): r.update(members(b.get_definition() or b))
        elif d.kind in(K.FIELD_DECL,K.VAR_DECL): r[d.spelling]=c.spelling
    F[u]=r; return r
bad=set()
def walk(c,m,scopes):
    for d in c.get_children():
        if d.kind in(K.VAR_DECL,K.PARM_DECL) and d.spelling:
            if d.spelling in m: bad.add((str(d.location.file),d.location.line,d.spelling,'hides '+m[d.spelling]+' member'))
        if d.kind in(K.CLASS_DECL,K.STRUCT_DECL): continue
        walk(d,m,scopes)
def top(c,mine):
    for d in c.get_children():
        f=d.location.file
        if c.kind==K.TRANSLATION_UNIT and (not f or not (str(f).startswith('./') or not str(f).startswith('/'))): continue
        if d.kind in(K.NAMESPACE,K.CLASS_DECL,K.STRUCT_DECL,K.LINKAGE_SPEC,K.UNEXPOSED_DECL): top(d,mine)
        elif d.kind in(K.CXX_METHOD,K.CONSTRUCTOR,K.DESTRUCTOR) and d.is_definition():
            p=d.semantic_parent; p=p.get_definition() or p; (d.is_static_method() or walk(d,members(p),[]))
ix=C.Index.create()
for f in sys.argv[2:]:
    t=ix.parse(f,args=args)
    e=[x for x in t.diagnostics if x.severity>=3]
    if e: print(f,len(e),'errors, first:',e[0])
    top(t.cursor,None); print('looked at',f,flush=True)
for b in sorted(bad): print(*b)
