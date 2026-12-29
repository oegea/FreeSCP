#!/usr/bin/env python3
"""How long the test servers see a file that was just deleted on this side of the shared directory (Docker on macOS).

Usage: mountlag.py <data-dir>/sshhome/lagtest       (no FreeSCP involved; measured 2026-12-29: up to about a second)
"""
import os,sys,time,subprocess,shutil
H=sys.argv[1]
sh='while read x; do for d in /config/lagtest/mv /config/lagtest/mv/d; do ls $d 2>/dev/null | grep -qx old.txt && printf "listed "; [ -e $d/old.txt ] && printf "exists "; mv $d/new.tmp $d/old.txt 2>&1 | tr "\\n" " "; done; echo .; done'
p=subprocess.Popen(['docker','exec','-i','-u','winscp','freescp-e2e-sshd','sh','-c',sh],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
for delay in (0,0.05,0.2,0.5,1,2):
    seen=0
    for i in range(15):
        shutil.rmtree(H+'/mv',ignore_errors=True); os.makedirs(H+'/mv/d')
        for d in ('/mv','/mv/d'):
            open(H+d+'/old.txt','w').write('target'); 
        # the server has looked at them (as the run before did)
        for d in ('/mv','/mv/d'):
            os.unlink(H+d+'/old.txt'); open(H+d+'/new.tmp','w').write('n')
        os.system(f"chmod -R 777 '{H}/mv'"); time.sleep(delay)
        p.stdin.write('x\n'); p.stdin.flush(); out=p.stdout.readline().strip()
        if out!='.': seen+=1; last=out
    print(f'{delay} s after deleting: wrong in {seen} of 15',last if seen else '')
p.stdin.close()
