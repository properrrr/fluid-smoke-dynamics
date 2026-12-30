import re,pathlib as p,concurrent.futures as cf,subprocess as sp
P=p.Path
for x in P("vise/sdk/include").glob("*.*"):
 if x.suffix not in (".h",".hpp"):continue
 s=x.read_text().replace('[REDACTED]','MASKED').replace('kPersCharMASKED = 0xD058819Fu','kPersCharMASKED2 = 0xD058819Fu')
 if s.count('bool is_MASKED(')>1:
  i=s.rfind('bool is_MASKED(');s=s[:i]+s[i:].replace('bool is_MASKED(','bool is_MASKED2(')
 (P('sdk')/x.name.replace('[REDACTED]','MASKED')).write_text(s)
jobs=[];txt=''
for key,pref in [('PASSES',''),('NEAR_PASSES','Near')]:
 for name in re.search('set\\('+key+' ([^)]+)',P('CMakeLists.txt').read_text())[1].split():
  dest=pref+name
  txt+='#include "'+dest+'.h"\n'
  jobs.append(['dx/bin/dxc','-nologo','-T','cs_6_0','-O3']+(['-D','NEAR=1'] if pref else [])+['-E',name,'-Fh','gen/'+dest+'.h','-Vn','g_'+dest,'src/smoke.hlsl'])
P('gen/shaders.h').write_text(txt)
with cf.ThreadPoolExecutor(5) as pool:list(pool.map(sp.check_call,jobs))
