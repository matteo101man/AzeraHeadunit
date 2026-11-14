"""Correct an already-live native UI test without restarting its process."""
from pathlib import Path
import os,time,json
ROOT=Path(__file__).resolve().parents[3]
control=ROOT/'analysis/emulator-tools/azera-safe-menu-bt-menus-control-1791403653523219400.txt'
actions=[('open-homebrew',620,36),('open-music',116,318),('phones',500,142),
         ('details',675,142),('music',310,142),('back',735,100),('return',700,435)]
rows=[];sequence=100
for label,x,y in actions:
 for action in ('PENDOWN','PENUP'):
  sequence+=1
  staged=control.with_suffix('.review-pending')
  staged.write_text(f'{sequence} {action} {x} {y}\n')
  os.replace(staged,control)
  rows.append(dict(label=label,sequence=sequence,action=action,x=x,y=y,unixTime=time.time()))
  time.sleep(1 if action=='PENDOWN' else 2)
Path(__file__).with_name('native-manual-input.json').write_text(json.dumps(rows,indent=2)+'\n')
print('Live corrective inputs complete')
