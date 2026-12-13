"""Generate native_db.inc (id, name, cell count, confidence) from ViceHook's data/natives-1794606036.json."""
import json, sys
db = json.load(open(sys.argv[1]))["natives"]
rows = [f'{{0x{int(v["id"],16):016X}ull,"{n}",{v["args"]},"{v["confidence"]}"}},' for n, v in db.items()]
open("native_db.inc", "w").write("struct NDB{unsigned long long id; const char* name; int args; const char* conf;};\nstatic const NDB kNDB[]={\n" + "\n".join(rows) + "\n};\n")
