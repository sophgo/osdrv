import excel_gold as g
xl,nf,meta=g.load_gold()
computed=g.solve(xl)
cached=g.read_cached()
# Only compare cells whose cached value is numeric (register values), skip error/string display cells
total=match=mismatch=0
errs=[]
for sname,cells in cached.items():
    su=sname.upper()
    for ref,(val,has_f,ftext) in cells.items():
        if not has_f: continue
        if not isinstance(val,(int,float)) or isinstance(val,bool): continue
        total+=1
        comp=computed.get(su,{}).get(ref)
        if comp is None: continue
        try:
            ok=abs(float(comp)-float(val))<1e-6
        except (TypeError,ValueError):
            ok=(str(comp)==str(val))
        if ok: match+=1
        else:
            mismatch+=1
            errs.append((sname,ref,ftext,val,comp))
print('NUMERIC formula cells: %d, matched: %d, mismatched: %d'%(total,match,mismatch))
for e in errs[:60]: print('  MM',e)
