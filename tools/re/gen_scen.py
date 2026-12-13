import json,collections,re
r=json.load(open('scen.json'))
def clean(d):
    d=d.replace('ambient@scenarios@','')
    d=re.sub(r'@(average|xxl)@','@',d)
    d=re.sub(r'@base(@lod)?$','',d); d=re.sub(r'@lod$','',d)
    return d
NICE={'armscrossed':'Arms Crossed','applysuntanlotion':'Apply Sun Lotion','cellphone':'Cellphone','checkmap':'Check Map','handheldfood':'Handheld Food','gangvibe':'Gang Vibe','inwater':'In Water','edgeofpool':'Edge of Pool','inpool':'In Pool','backonwall':'Back on Wall','noback':'No Back','attable':'At Table','atbar':'At Bar','watchtv':'Watch TV','beachchair':'Beach Chair','cabanabed':'Cabana Bed','onback':'On Back','onleft':'On Left','onright':'On Right','onleftside':'On Left Side','onrightside':'On Right Side','handsinair':'Hands in Air','withproprhand':'With Prop','payterminal':'Pay Terminal','proteinshake':'Protein Shake','leafblower':'Leaf Blower','hedgetrimmer':'Hedge Trimmer','hedgeclippers':'Hedge Clippers','weedwacker':'Weed Wacker','pushbroom':'Push Broom','withpushbroom':'with Push Broom','withstrawbroom':'with Straw Broom','withdustpan':'with Dustpan','spraybottle':'Spray Bottle','takephoto':'Take Photo','grabberarm':'Grabber Arm','frontraises':'Front Raises','bicepcurls':'Bicep Curls','lateralraises':'Lateral Raises','botharmsalternating':'Both Arms Alternating','surveyconstruction':'Survey Construction','chairmuskoka':'Muskoka Chair','barstool':'Bar Stool','armchair':'Armchair','deepseat':'Deep Seat','benchpress':'Bench Press','squatrack':'Squat Rack','exercisebike':'Exercise Bike','pullupbar':'Pull-up Bar','itemuse':'Item'}
def pretty(parts):
    out=[]
    for p in parts:
        w=NICE.get(p) or p.replace('_',' ').title()
        out.append(w)
    return ' '.join(out)
GROUPS=['Stand','Sit','Lean','Lying Down','Dance','Smoke & Drink','Phone & Camera','Workout','Work & Chores','Jason','Lucia','Buddies','Kneel & Squat','Cower','Props & Items','Vehicles','Swim','Animals','Other']
gi={g:i for i,g in enumerate(GROUPS)}
rows=[]
for h,(fn,dicts,ncas) in r.items():
    h=int(h,16)
    file=fn.replace('.zmt','')
    if file.startswith('levdes') or file in ('lookat','code','weapon','kit_ped_prop','worldevents_excon','worldevents_gym'):
        continue
    cl=[clean(d) for d in dicts]
    # strip gender/variant tokens for label
    toks=None
    if cl:
        segs=[c.split('@') for c in cl]
        base=[s for s in segs[0] if not re.match(r'^(male|female)_[a-z]$',s)]
        label=pretty(base)
        genders=sorted(set(t for s in segs for t in s if re.match(r'^(male|female)_[a-z]$',t)))
        g2=sorted(set(t.split('_')[0] for t in genders))
        if g2: label+=' ('+', '.join(x.capitalize() for x in g2)+')'
        first=base[0] if base else ''
        b=' '.join(base)
    else:
        label='%s scenario %08X'%(file.replace('_',' ').title(),h); b=file; first=file
    # group
    if file.startswith('animals'): g='Animals'
    elif 'characters jason' in b and 'buddy' not in b: g='Jason'
    elif 'characters lucia' in b and 'buddy' not in b: g='Lucia'
    elif 'buddy' in b: g='Buddies'
    elif 'dance' in b: g='Dance'
    elif re.search(r'smoke|drink|blunt|pipe',b): g='Smoke & Drink'
    elif re.search(r'cellphone|camera|selfie|tablet|laptop|computer',b): g='Phone & Camera'
    elif re.search(r'barbell|dumbbell|curls|squats|burpee|stretch|pushup|situp|yoga|benchpress|treadmill|pullup|exercise|lateralraises|jog',b): g='Workout'
    elif re.search(r'clean|sweep|mop|rake|hose|weld|drill|hammer|leafblower|hedge|weedwacker|till|construction|clipboard|scan|workbench|inspect|shopkeeper|chop|wateringcan|grabber|survey|flagger',b): g='Work & Chores'
    elif first=='stand': g='Stand'
    elif first=='sit': g='Sit'
    elif first=='lean': g='Lean'
    elif first=='lying': g='Lying Down'
    elif first in('kneel','squat') or file in ('kneel','squat'): g='Kneel & Squat'
    elif first=='cower' or file=='cower': g='Cower'
    elif first in ('itemuse','prop','carry') or file in ('itemuse','prop','carry','megascenarios','lite','shared'): g='Props & Items'
    elif first=='vehicle' or file=='vehicle': g='Vehicles'
    elif file=='swim' or first=='swim': g='Swim'
    elif file in('stand',): g='Stand'
    elif file in('sit',): g='Sit'
    elif file in('lean',): g='Lean'
    elif file in('lying',): g='Lying Down'
    elif file=='player': g='Other'
    else: g='Other'
    for pre in ('Characters Jason ','Characters Lucia ','Characters '):
        if label.startswith(pre): label=label[len(pre):]
    for pre in ('Stand ','Sit ','Lean ','Lying ','Item '):
        if label.startswith(pre) and g in ('Stand','Sit','Lean','Lying Down') : label=label[len(pre):]
    if not label.strip() or label.startswith('('): label=(first.title()+' '+label).strip()
    rows.append((gi[g],label,h,1 if cl else 0))
# dedupe identical labels within group by appending index
cnt=collections.Counter((g,l) for g,l,h,k in rows); seen=collections.Counter()
final=[]
for g,l,h,k in sorted(rows,key=lambda x:(x[0],-x[3],x[1])):
    if cnt[(g,l)]>1:
        seen[(g,l)]+=1; l='%s #%d'%(l,seen[(g,l)])
    final.append((g,l,h))
import os
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'src', 'animations_data.inc'),'w') as f:
    f.write('// GENERATED by tools/gen_scen.py from the game\'s scenario infos (data/scenario/info) and conditional anims:\n')
    f.write('// each scenario labelled from the clip dictionaries it plays. Do not edit by hand.\n')
    f.write('static const char* const kGroups[] = {'+', '.join('"%s"'%g for g in GROUPS)+'};\n')
    f.write('static const AnimEntry kAnims[] = {\n')
    for g,l,h in final: f.write('    {0x%08Xu, %d, "%s"},\n'%(h,g,l.replace('"','')))
    f.write('};\n')
c=collections.Counter(GROUPS[g] for g,l,h in final); print(len(final),c)
