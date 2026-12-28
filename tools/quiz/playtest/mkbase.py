from g import *
g=Game(); e=g.e; e.run(5); e.load(open('/tmp/boot.st','rb').read()); e.run(2)
ok=g.script("""
	givemon SPECIES_SNORLAX, 100
	givemon SPECIES_DRAGONITE, 100
	givemon SPECIES_LAPRAS, 100
	givemon SPECIES_ALAKAZAM, 100
	givemon SPECIES_ARCANINE, 100
	givemon SPECIES_VENUSAUR, 100
	setflag FLAG_SYS_POKEMON_GET
	setflag FLAG_SYS_POKEDEX_GET
	setflag FLAG_SYS_B_DASH
	special HealPlayerParty
	end
""")
g.wait_idle(200)
# fast text
sb2=g.sb2(); b=e.r8(sb2+0x14); e.w8(sb2+0x14,(b&~7)|2)
print(ok,g.party(),g.idle())
open('/tmp/base6.st','wb').write(e.save())
