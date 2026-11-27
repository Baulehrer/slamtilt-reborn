#!/usr/bin/env python3
"""Freeze bounded startup scalars; graphics/code are copied from user originals."""
import json,struct
from pathlib import Path
import pefile
from pirate_adventure_oracle import ROOT,digest

def main():
    game=ROOT/'build/corpus/win95/_dokumente/Slam_Tilt_Win_RIP_EN/Game Files/SLAMTILT'
    raw=(game/'SLAMTILT.EXE').read_bytes();pe=pefile.PE(data=raw);image=bytearray(0x100000)
    image[:pe.OPTIONAL_HEADER.SizeOfHeaders]=raw[:pe.OPTIONAL_HEADER.SizeOfHeaders]
    for s in pe.sections:
        if s.PointerToRawData:image[s.VirtualAddress:s.VirtualAddress+s.SizeOfRawData]=raw[s.PointerToRawData:s.PointerToRawData+s.SizeOfRawData]
    dat=(game/'DAT/MEAN.DAT').read_bytes();main=(game/'DAT/MAIN.DAT').read_bytes()
    image[0xa0000:0xa0000+192000]=dat[0x1594c8:0x1594c8+192000]
    image[0xd0000:0xd0000+len(main)]=main
    prepared=ROOT/'build/oracle/mean-full-game'
    expected=(prepared/'human-image.bin').read_bytes();runtime=(prepared/'human-runtime.bin').read_bytes()
    assert dat==(prepared/'human-dat.bin').read_bytes(),'Retail DAT differs from canonical'
    assert len(expected)==len(image) and len(runtime)==0x10000
    assert len(dat[0x1594c8:0x1594c8+192000])==192000
    words=[[i,struct.unpack_from('<I',expected,i)[0]]for i in range(0,len(expected),4)if expected[i:i+4]!=image[i:i+4]]
    assert all(0x52000<=a<0x70000 for a,v in words),'No code or asset patches permitted'
    r=bytearray(0x10000);r[0xc000:0xc000+2400]=struct.pack('<HH',320,0)*600
    rw=[[i,struct.unpack_from('<I',runtime,i)[0]]for i in range(0,len(runtime),4)if runtime[i:i+4]!=r[i:i+4]]
    for a,v in words:struct.pack_into('<I',image,a,v)
    for a,v in rw:struct.pack_into('<I',r,a,v)
    assert bytes(image)==expected and bytes(r)==runtime
    recipe=dict(format=1,table='Mean Machines',build_sha256=digest(raw),input_sha256={'MEAN.DAT':digest(dat),'MAIN.DAT':digest(main)},
        files_sha256={'MEAN.DAT':digest(dat),'MAIN.DAT':digest(main),'mean-prepared/human-image.bin':digest(expected),'mean-prepared/human-runtime.bin':digest(runtime)},
        image_size=0x100000,canvas=[0xa0000,0x1594c8,192000],main_offset=0xd0000,image_words=words,runtime_words=rw,
        provenance='Bounded post-F1 canonical startup from pirate_full_tick_oracle.py --table mean, not recovered full loader. PE sections/code, MAIN data and table pixels copied from user originals. Scalar initialization only; no original code or assets embedded. Zero raw-pointer BSS; original damage buffer600rows at runtime+c000.')
    metadata=dict(build_sha256=recipe['build_sha256'],dat_sha256=recipe['input_sha256']['MEAN.DAT'],context_hashes={'human-image.bin':digest(expected),'human-runtime.bin':digest(runtime),'human-dat.bin':digest(dat)})
    summary_bytes=(json.dumps(metadata,sort_keys=True,separators=(',',':'))+'\n').encode()
    recipe['summary']=metadata
    recipe['files_sha256']['mean-prepared/summary.json']=digest(summary_bytes)
    (ROOT/'analysis/import/mean-original-startup.json').write_text(json.dumps(recipe,indent=2)+'\n')
    evidence=dict(status='VERIFIED',table='mean',recipe='analysis/import/mean-original-startup.json',generator='tools/mean_original_import_recipe.py',canonical='build/oracle/mean-full-game',build_sha256=recipe['build_sha256'],input_sha256=recipe['input_sha256'],files_sha256=recipe['files_sha256'],image_scalar_count=len(words),runtime_scalar_count=len(rw),image_scalar_range=[min(a for a,v in words),max(a for a,v in words)],runtime_words=rw,canvas=recipe['canvas'],main_offset=recipe['main_offset'],canonical_image_exact=True,canonical_runtime_exact=True,canonical_dat_exact=True,scope='Canonical bounded post-F1 startup; no code or pixel patches, no original assets embedded.')
    (ROOT/'analysis/mean-original-import-recipe.json').write_text(json.dumps(evidence,indent=2)+'\n')
    print(len(words),'image scalars,',len(rw),'runtime scalars;5files byte-exact')
if __name__=='__main__':main()
