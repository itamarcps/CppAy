#!/usr/bin/env python3
"""Assemble native tracker diagnostics using unchanged AY_Emul routines and shared oracle synth."""
import argparse, pathlib, re, subprocess
ROOT=pathlib.Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=pathlib.Path,default=ROOT/'build-legacy/oracle-legacy.pas');p.add_argument('--compiler',default='fpc');a=p.parse_args()
s=(ROOT/'reference/oracle/oracle-observed.pas').read_text();original=(ROOT/'docs/Ay_Emul/Players.pas').read_text()
def between(start,end):return original[original.index(start):original.index(end,original.index(start))]
def routine(name):
 start=original.rindex('procedure '+name+'(')
 end=original.find('\nprocedure ',start+10)
 return original[start:end]
s=s.replace('type\n ModTypes', 'type\n'+between(' PPT2_Channel_Parameters =',' PSTP_Channel_Parameters =')+'\n ModTypes',1)
s=s.replace('case Boolean of','case integer of',1).replace('False:(Index:','0:(Index:',1).replace('True:(PT3_MusicName:','1:(PT3_MusicName:',1)
s=s.replace('PT3_PositionList:array[0..65535-201]of byte);','''PT3_PositionList:array[0..65535-201]of byte);
 2:(PT2_Delay,PT2_NumberOfPositions,PT2_LoopPosition:byte;PT2_SamplesPointers:array[0..31]of word;PT2_OrnamentsPointers:array[0..15]of word;PT2_PatternsPointer:word;PT2_MusicName:array[0..29]of char;PT2_PositionList:array[0..65535-131]of byte);
 3:(ST_Delay:byte;ST_PositionsPointer,ST_OrnamentsPointer,ST_PatternsPointer:word);''',1)
s=s.replace('PT3_C:PT3_Channel_Parameters;end;','PT3_C:PT3_Channel_Parameters;PT2:PT2_Parameters;PT2_A,PT2_B,PT2_C:PT2_Channel_Parameters;STC:STC_Parameters;STC_A,STC_B,STC_C:STC_Channel_Parameters;end;',1)
s=s.replace('procedure Init;var n,i,b:integer;', 'const\n'+between(' ST_Table: array[0..95] of word =',' {SQ-Tracker}')+'\n'+routine('PT2_Get_Registers')+'\n'+routine('STC_Get_Registers')+'\n'+routine('GetTimePT2')+'\n'+routine('GetTimeSTC')+'\nprocedure Init;var n,i,b:integer;',1)
# Observe direct register assignments at the same sites as the established PT3 observer.
for chan in ('A','B','C'):
 s=s.replace('SoundChip[CNum].RegisterAY.Ton'+chan+' := PlParams[CNum].PT2_'+chan+'.Ton;', 'SoundChip[CNum].RegisterAY.Ton'+chan+' := PlParams[CNum].PT2_'+chan+'.Ton; Observe('+str(2*('ABC'.index(chan)))+',PlParams[CNum].PT2_'+chan+'.Ton); Observe('+str(2*('ABC'.index(chan))+1)+',PlParams[CNum].PT2_'+chan+'.Ton shr 8);')
 s=s.replace('SoundChip[CNum].RegisterAY.Ton'+chan+' := PlParams[CNum].STC_'+chan+'.Ton;', 'SoundChip[CNum].RegisterAY.Ton'+chan+' := PlParams[CNum].STC_'+chan+'.Ton; Observe('+str(2*('ABC'.index(chan)))+',PlParams[CNum].STC_'+chan+'.Ton); Observe('+str(2*('ABC'.index(chan))+1)+',PlParams[CNum].STC_'+chan+'.Ton shr 8);')
for name in ('PT2','STC'):
 start=s.index('procedure '+name+'_Get_Registers(',s.index('const\n ST_Table'));end=s.index('\nprocedure ',start+10);body=s[start:end]
 body=body.replace('   Inc(PlConsts[CNum].Global_Tick_Counter);','   Observe(6,SoundChip[CNum].RegisterAY.Noise);Observe(11,SoundChip[CNum].RegisterAY.Index[11]);Observe(12,SoundChip[CNum].RegisterAY.Index[12]);\n   Inc(PlConsts[CNum].Global_Tick_Counter);') if name=='PT2' else body.replace(' Inc(PlConsts[CNum].Global_Tick_Counter);',' Observe(6,SoundChip[CNum].RegisterAY.Noise);Observe(11,SoundChip[CNum].RegisterAY.Index[11]);Observe(12,SoundChip[CNum].RegisterAY.Index[12]);\n Inc(PlConsts[CNum].Global_Tick_Counter);')
 s=s[:start]+body+s[end:]
start=original.rfind('   else if ',0,original.index('     with PlParams[n].STC, PLConsts[n].RAM^ do'));init_stc=original[start:original.index('   else if FType = FT.FLS then',start)];init_stc=init_stc[init_stc.index('    begin'):].rstrip()
start=original.rfind('   else if ',0,original.index('     with PlParams[n].PT2, PLConsts[n].RAM^ do'));init_pt2=original[start:original.index('   else if FType = FT.PT3 then',start)];init_pt2=init_pt2[init_pt2.index('    begin'):].rstrip()
s=s.replace('var module:ModTypes;', 'procedure InitLegacy(stc:Boolean);var n,i:integer;begin n:=0;if stc then '+init_stc+' else '+init_pt2+';end;\nvar module:ModTypes;')
s=s.replace('Tm:=0;Lp:=0;GetTimePT3(@module,Tm,Lp);', "Tm:=0;Lp:=0;if LowerCase(ExtractFileExt(ParamStr(1)))='.stc' then GetTimeSTC(@module,Tm) else GetTimePT2(@module,Tm,Lp);")
s=s.replace(' Init;SoundChip[0]', " InitLegacy(LowerCase(ExtractFileExt(ParamStr(1)))='.stc');SoundChip[0]")
s=s.replace('PT3_Get_Registers(0);if TSMode then PT3_Get_Registers(1);',"if LowerCase(ExtractFileExt(ParamStr(1)))='.stc' then STC_Get_Registers(0) else PT2_Get_Registers(0);")
# Legacy modules do not contain the PT3 TurboSound/version header.
start=s.index(' PLConsts[0].RAM:=@module;PLConsts[0].Version:=6;');end=s.index('\n Tm:=',start);s=s[:start]+' PLConsts[0].RAM:=@module;'+s[end:]
# Size the capture for the actual integer IRQ/PCM clocks; nominal seconds
# underallocate long songs. This changes buffer capacity, not synthesis.
s=s.replace('BufferLength:=round(Tm*SampleRate/InterruptHz)+1000;', 'BufferLength:=round(Extended(Tm)*round(AY_Freq/InterruptHz/8)*65536/round(AY_Freq/SampleRate/8*65536))+1000;')
s=s.replace('TraceEnabled:=True;', "TraceEnabled:=GetEnvironmentVariable('ORACLE_TRACE_OFF')<>'1';")
# Add each player, its initial state and its timing routine from Players.pas.
def add_player(name,variant=None,table=None,time_args='Tm,Lp',load=''):
 global s
 cond="LowerCase(ExtractFileExt(ParamStr(1)))='."+name.lower()+"'"
 types=re.search(r' '+name+r'_Channel_Parameters = record.*? '+name+r'_Parameters = record.*?\n end;',original,re.S)[0]
 s=s.replace('\n ModTypes =', '\n'+types+'\n ModTypes =',1)
 if variant:
  header=between('     '+str(variant)+': (','     '+str(variant+1)+': (')
  s=s.replace(' end;\n PModTypes=',header+' end;\n PModTypes=',1)
 fields=f'{name}:{name}_Parameters;{name}_A,{name}_B,{name}_C:{name}_Channel_Parameters;'
 s=s.replace('PT3:PT3_Parameters;',fields+'PT3:PT3_Parameters;',1)
 body=routine(name+'_Get_Registers')
 for i,ch in enumerate('ABC'):
  tone='SoundChip[CNum].RegisterAY.Ton'+ch
  body=re.sub(re.escape(tone)+r' := [^;]+;',lambda m:m[0]+f' Observe({2*i},{tone}); Observe({2*i+1},{tone} shr 8);',body)
 end=body.rindex('\nend;')
 body=body[:end]+'\n Observe(6,SoundChip[CNum].RegisterAY.Noise);Observe(11,SoundChip[CNum].RegisterAY.Index[11]);Observe(12,SoundChip[CNum].RegisterAY.Index[12]);'+body[end:]
 inits=original[original.index(' procedure InitTrackerModule'):]
 start=inits.index('if FType = FT.'+name+' then')
 start=inits.index('    begin',start)
 init=inits[start:inits.index('\n    end',start)+8].strip()
 decl='const\n'+re.search(' '+table+r': array.*?\);',original,re.S)[0]+'\n' if table else ''
 s=s.replace('procedure InitLegacy(',decl+body+'\n'+routine('GetTime'+name)+f'\nprocedure Init{name};var n,b:integer;begin n:=0;'+init+';end;\nprocedure InitLegacy(',1)
 s=s.replace(' Tm:=0;Lp:=0;',(' if '+cond+' then '+load+';\n' if load else '')+' Tm:=0;Lp:=0;if '+cond+f' then GetTime{name}(@module,{time_args}) else ',1)
 s=s.replace(' InitLegacy(LowerCase',f' if {cond} then Init{name} else InitLegacy(LowerCase',1)
 marker='Ordinal:=0; '
 s=s.replace(marker,marker+f'if {cond} then {name}_Get_Registers(0) else ',1)

# Fast Tracker
add_player('FTC',8,'FTCNoteTable2',load="""begin
 if (module.FTC_MusicName[67]='0') and (module.FTC_MusicName[68] in ['0'..'9']) then
 PLConsts[0].Version:=Ord(module.FTC_MusicName[68])-$30 end""")

# Flash Tracker
loader=between('       i := Module.FLS_OrnamentsPointer - 16;', '     else if FType = FT.GTR then').rstrip()
loader=loader.replace('Err := ErFLSAddrNotDetected','RaiseBadFileStructure')
s=s.replace('var module:ModTypes;', 'procedure LoadFLS(var Module:ModTypes;MLen:integer);var i,i1,i2,j:integer;pwrd:PWord;begin\n'+loader+';\nvar module:ModTypes;',1)
add_player('FLS',10,time_args='Tm',load='LoadFLS(module,size)')

# Global Tracker
loader=between('       with Module do\n        begin\n         pwrd := @GTR_SamplesPointers','     else if FType = FT.ST1 then')
s=s.replace('var module:ModTypes;', 'procedure LoadGTR(var Module:ModTypes);var i,j:integer;pwrd:PWord;begin\n'+loader+';end;\nvar module:ModTypes;',1)
add_player('GTR',12,load='LoadGTR(module)')

# Fuxoft AY Language
s=s.replace('RAM:PModTypes;Version','RAM:PModTypes;Address,amad_andsix,Version',1)
s=s.replace(' ModTypes =',' FXM_Stek = packed array of word;\n ModTypes =',1)
s=s.replace(' PLConsts:array',' FXM_StekA,FXM_StekB,FXM_StekC:FXM_Stek;\n PLConsts:array',1)
read_module='if size>65536 then Halt(3);BlockRead(input,module,size);'
s=s.replace(read_module,"""if LowerCase(ExtractFileExt(ParamStr(1)))='.fxm' then begin
 if size<12 then RaiseBadFileStructure;
 Seek(input,4);BlockRead(input,PlConsts[0].Address,2);
 if PlConsts[0].Address+size-6>65536 then RaiseBadFileStructure;
 BlockRead(input,module.Index[PlConsts[0].Address],size-6)
 end else begin """+read_module+'end;',1)
add_player('FXM',table='FXM_Table',time_args='PlConsts[0].Address,Tm,Lp',load='PlConsts[0].amad_andsix:=31')

# Pro Sound Maker
add_player('PSM',13,'PSM_Table')

# Each tracker supplies its original record layouts, initializer and procedures.
def add_tracker(name, first, last, next_channel, condition, prepare=''):
 global s
 header=between('     '+str(first)+': (','     '+str(last+1)+': (')
 header=re.sub(r'^     (\d+):',lambda m:'     '+str(int(m[1])+20)+':',header,flags=re.M)
 s=s.replace(' end;\n PModTypes=',header+' end;\n PModTypes=',1)
 types=between(' P'+name+'_Channel_Parameters =',' P'+next_channel+'_Channel_Parameters =')
 s=s.replace('\n ModTypes =', '\n'+types+'\n ModTypes =',1)
 marker='PT3_C:PT3_Channel_Parameters;'
 s=s.replace(marker,marker+f'{name}:{name}_Parameters;{name}_A,{name}_B,{name}_C:{name}_Channel_Parameters;',1)
 body=routine(name+'_Get_Registers')
 for i,ch in enumerate('ABC'):
  assign=f'SoundChip[CNum].RegisterAY.Ton{ch} := PlParams[CNum].{name}_{ch}.Ton;'
  body=body.replace(assign,assign+f' Observe({2*i},PlParams[CNum].{name}_{ch}.Ton); Observe({2*i+1},PlParams[CNum].{name}_{ch}.Ton shr 8);')
 body=body.replace(' Inc(PlConsts[CNum].Global_Tick_Counter);',' Observe(6,SoundChip[CNum].RegisterAY.Noise);Observe(11,SoundChip[CNum].RegisterAY.Index[11]);Observe(12,SoundChip[CNum].RegisterAY.Index[12]);\n Inc(PlConsts[CNum].Global_Tick_Counter);')
 pos=re.search(r'^     with PlParams\[n\]\.'+name+r'\b',original,re.M).start()
 init=original[original.rindex('\n   else if ',0,pos):original.index('\n   else if ',pos)]
 init=init[init.index('    begin'):].strip()
 marker='procedure Init;'
 s=s.replace(marker,body+'\n'+routine('GetTime'+name)+'\nprocedure Init'+name+'; const n=0;\n'+init+';\n'+marker,1)
 for marker,call in [('Tm:=0;Lp:=0;',f'GetTime{name}(@module,Tm,Lp)'),('Ordinal:=0; ',f'{name}_Get_Registers(0)')]:
  s=s.replace(marker,marker+'if '+condition+' then '+call+' else ',1)
 s=s.replace(' InitLegacy(LowerCase',' if '+condition+' then Init'+name+' else InitLegacy(LowerCase',1)
 if prepare:
  s=s.replace(' Tm:=0;', '\n '+prepare+'\n Tm:=0;',1)
s=s.replace('var module:ModTypes;', 'var ext:string; j,i1,i2:integer; pwrd:PWord; module:ModTypes;')
s=s.replace(' PLConsts[0].RAM:=@module;', ' ext:=LowerCase(ExtractFileExt(ParamStr(1))); PLConsts[0].RAM:=@module;')

# ASC0 inserts the missing loop byte before the shared ASC player sees it.
s=s.replace('const\n ST_Table:', 'const\n'+between(' ASM_Table:', ' {Sound Tracker}')+' ST_Table:',1)
load=between('       with Module do\n        begin\n         if MLen >= 65535','     else if FType = FT.SQT')
add_tracker('ASC',2,3,'PSC',"(ext='.asc') or (ext='.as0')","if ext='.as0' then "+load.strip().replace('MLen','size')+';')

# STP stores absolute addresses in the trailing pointer tables.
load=between('         i1 := (MLen - STP_PatternsPointer)', '      end\n     else if FType = FT.ASC0')
add_tracker('STP',4,4,'ASC',"ext='.stp'", """if ext='.stp' then with module do begin
 j:=PWord(@Index[STP_PatternsPointer])^-10;
 if CompareByte(Index[10], 'KSA SOFTWARE COMPILATION OF '[1],28)=0 then Dec(j,53);
 if j<0 then RaiseBadFileStructure;
"""+load.strip().replace('MLen','size'))

# SQT relocates only the pointers through the highest referenced pattern.
s=s.replace(' ST_Table: array',between(' SQT_Table:', ' {Fuxoft AY Language}')+' ST_Table: array',1)
load=between('       with Module do\n        begin\n         i := SQT_SamplesPointer','     else if FType = FT.FTC')
add_tracker('SQT',11,11,'FTC',"ext='.sqt'","if ext='.sqt' then "+load.strip()+';')

# PSC selects absolute or relative instrument pointers by its version digit.
add_tracker('PSC',7,7,'SQT',"ext='.psc'","""if ext='.psc' then begin
 PLConsts[0].Version:=7;
 if module.PSC_MusicName[8] in ['0'..'9'] then PLConsts[0].Version:=Ord(module.PSC_MusicName[8])-$30;
 end;""")

# PT1 uses the shared PT3 Sound Tracker tone table.
add_tracker('PT1',9,9,'FLS',"ext='.pt1'")
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(s)
subprocess.run([a.compiler,'-Fu'+str(ROOT/'reference/toolchain/usr/lib/fpc/3.2.2/units/x86_64-linux/rtl'),str(a.output)],check=True)
