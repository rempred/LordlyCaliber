'use strict';
// The remaining tool assembly belongs to High Attack.
const fs=require('node:fs'),path=require('node:path'),os=require('node:os');
const {execFileSync}=require('node:child_process');
module.exports=function assembleDisplayTool(name,site,definition={}) {
 const native=path.resolve(__dirname,'../..'),src=path.join(native,'game/tools');
 const dir=fs.mkdtempSync(path.join(os.tmpdir(),'lc-wave33-tool-'));
 try {
  if(name!=='high-attack')throw Error('Display callers are compiled from C');
  const code=fs.readFileSync(path.join(src,site.source),'utf8');
  const symbols=definition.symbols;
  fs.writeFileSync(path.join(dir,'owner.s'),'.set noat\n.set noreorder\n.section .owner,"ax"\n.balign 4\n'+code);
  fs.writeFileSync(path.join(dir,'owner.ld'),Object.entries(symbols).map(([k,v])=>`${k} = 0x${v.toString(16)};`).join('\n')+`\nSECTIONS { .owner 0x${site.ram.toString(16)} : { *(.owner) } }`);
  const run=(tool,args)=>execFileSync(path.join(process.env.LORDLY_N64_TOOLCHAIN||path.join(native,'.local/n64-toolchain'),tool+'.exe'),args,{cwd:dir,windowsHide:true,stdio:'pipe'});
  run('mips-kmc-elf-as',['--vr4300mul-off','-G','0','-mips3','-mabi=32','-EB','-o','owner.o','owner.s']);
  run('mips-kmc-elf-ld',['-EB','-T','owner.ld','-o','owner.elf','owner.o']);
  run('mips-kmc-elf-objcopy',['-O','binary',...['.text','.data','.bss','.reginfo','.mdebug','.pdr','.comment'].map(s=>'--remove-section='+s),'owner.elf','owner.bin']);
  const bytes=fs.readFileSync(path.join(dir,'owner.bin'));
  if(bytes.length!==site.size)throw Error(`${name}/${site.name}: ${bytes.length} bytes, budget ${site.size}`);
  return bytes;
 } finally {
  if(path.dirname(path.resolve(dir))!==path.resolve(os.tmpdir()))throw Error('Unexpected display assembly temporary directory');
  fs.rmSync(dir,{recursive:true,force:true});
 }
};
