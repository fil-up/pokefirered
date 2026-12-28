from g import *
def boot(g,shots=False):
    e=g.e; e.run(300)
    for i in range(900):
        e.press('A',4,16)
        if i%12==11: e.press('START',4,16); e.press('A',4,16)
        if shots and i%25==0: e.shot(f'/tmp/boot_{i:03d}.png',1)
        if g.in_ow() and g.idle(): break
    return i
if __name__=='__main__':
    g=Game(); n=boot(g,True); print('presses',n,g.loc(),g.idle(),g.e.text(g.sb2(),8),'rival',g.e.text(g.sb1()+0x3A4C,8), 'gender', g.e.r8(g.sb2()+8))
    open('/tmp/boot.st','wb').write(g.e.save())
