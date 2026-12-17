"""Readable names, Wardrobe categories and Extra Pieces groups ("themes") for MetaPed pieces.

Used by gen_wardrobe2.py (the themes of catalog and kit pieces, the names of NPC kit pieces) and metaped_drawables.py
(the inventory of the game's MetaPed drawables in the name list).

A MetaPed drawable is named <family>_<body>_<index>_<pack>_<shape>_<part>, e.g. costumeanimal_mr1_004_regular_ws00_full:
family "costumeanimal" (category "costume" + style "animal"), body mr1 (men) / fr1 (women) / mb1 fb1 (big) / mo1 fo1
(old) / mk1 (kid) / mi1 (infant), index 004. family_name() turns the family into "Animal Costume", piece_name() adds the
index ("Animal Costume 5").
"""
import re

# Extra Pieces groups that gather pieces from every category (a piece stays in its own category too).
THEMES = ['Novelty Masks', 'Tactical & Military Gear', 'Police & Security Gear', 'Costumes', 'Uniforms & Workwear']

# Catalog and kit pieces by their English name: (Wardrobe category or None for any clothing category, regex).
THEME_RULES = {
    'Novelty Masks': [
        ('Masks', r'^(Senator|Creepy Man|Creepy Woman|Old Person|Caricature|Bigness|Luchador|Hockey) Mask$'),
    ],
    'Tactical & Military Gear': [
        ('Body Armor', r'^Body Armor$'),
        (None, r'\b(Tactical|Military|Army|Combat)\b'),  # Tactical Cargos, Military Shirt, US Army Jacket, Combat Boots...
        ('Pants', r'^Kneepad Utility Cargos$'),
        ('Masks', r'\bSki Mask$|^(Full|Half) Respirator$'),  # balaclavas and gas masks
    ],
    'Police & Security Gear': [
        (None, r'\b(Police|Sheriff|SWAT|VCPD|Duty Belt|Holster)\b'),
    ],
    'Costumes': [
        (None, r'\b(Costume|Onesie|Mascot Suit)\b'),
    ],
    'Uniforms & Workwear': [
        (None, r'\b(Uniform|Hazmat|Scrubs)\b'),
        ('Masks', r'^Surgical Mask$'),
        ('Helmets', r'^Flight Helmet$'),
        ('Shoes', r'\bWork Boots$'),
        ('Pants', r'^(Weathered )?Utility Pants$'),
    ],
}
_RULES = {t: [(c, re.compile(r)) for c, r in rs] for t, rs in THEME_RULES.items()}


def themes_of_name(name, category, group=0):
    """Theme indexes of a catalog / kit piece by its English name (clothing only: group 0)."""
    if group != 0 or not name:
        return []
    out = []
    for i, t in enumerate(THEMES):
        for c, rx in _RULES[t]:
            if (c is None or c == category) and rx.search(name):
                out.append(i)
                break
    return out


# ---- drawable families -------------------------------------------------------------------------------------------
# Family heads, longest first: (prefix, display noun, Wardrobe category key).
HEADS = [
    ('armortorso', 'Torso Armor', 'Body Armor'), ('armorloadout', 'Armor Loadout', 'Body Armor'),
    ('armorleg', 'Leg Armor', 'Body Armor'), ('armorarm', 'Arm Armor', 'Body Armor'), ('armor', 'Armor', 'Body Armor'),
    ('beltattachment', 'Belt Gear', 'Other'), ('beltbuckles', 'Belt Buckle', 'Other'), ('belt', 'Belt', 'Other'),
    ('holsterswaist', 'Waist Holster', 'Other'), ('holstersshoulder', 'Shoulder Holster', 'Other'),
    ('holstersleg', 'Leg Holster', 'Other'), ('holsters', 'Holster', 'Other'),
    ('costume', 'Costume', 'Coveralls & Unitards'), ('fullbody', 'Full Body Suit', 'Coveralls & Unitards'),
    ('masks', 'Mask', 'Masks'), ('helmet', 'Helmet', 'Helmets'), ('schelmet', 'Helmet', 'Helmets'),
    ('gloves', 'Gloves', 'Gloves'), ('goggles', 'Goggles', 'Glasses'), ('shades', 'Shades', 'Glasses'),
    ('specs', 'Glasses', 'Glasses'), ('hatcap', 'Cap', 'Hats & Caps'), ('hat', 'Hat', 'Hats & Caps'),
    ('badge', 'Badge', 'Other'), ('patch', 'Patch', 'Other'), ('pins', 'Pin', 'Other'),
    ('pants', 'Pants', 'Pants'), ('shorts', 'Shorts', 'Shorts'), ('tshirt', 'T-Shirt', 'T-Shirts & Tops'),
    ('shirt', 'Shirt', 'Shirts'), ('boots', 'Boots', 'Shoes'), ('shoes', 'Shoes', 'Shoes'),
    ('gilet', 'Vest', 'Vests & Gilets'), ('vest', 'Vest', 'Vests & Gilets'), ('coat', 'Coat', 'Jackets & Coats'),
    ('jacket', 'Jacket', 'Jackets & Coats'), ('dress', 'Dress', 'Dresses & Jumpsuits'), ('bra', 'Bra', 'Bras & Bikini Tops'),
    ('backpack', 'Backpack', 'Bags'), ('bagclip', 'Bag Clip', 'Bags'), ('bagstrap', 'Bag Strap', 'Bags'), ('bag', 'Bag', 'Bags'),
    ('gunstraps', 'Gun Sling', 'Other'), ('slings', 'Sling', 'Other'), ('wrap', 'Wrap', 'Other'),
    ('medical', 'Medical', 'Other'), ('watch', 'Watch', 'Watches'), ('strap', 'Strap', 'Bags'),
    # 0.12.0: the NPC kit pieces' families (npc_kits.py)
    ('necklace', 'Necklace', 'Necklaces & Chains'), ('neckweartie', 'Tie', 'Necklaces & Chains'),
    ('neckwearbowtie', 'Bow Tie', 'Necklaces & Chains'), ('neckwearsailortie', 'Sailor Tie', 'Necklaces & Chains'),
    ('neckwear', 'Neckwear', 'Necklaces & Chains'), ('piercings', 'Piercing', 'Piercings & Earrings'),
    ('rings', 'Ring', 'Rings'), ('skirt', 'Skirt', 'Skirts'), ('socks', 'Socks', 'Socks'),
    ('sweatshirt', 'Sweatshirt', 'Sweatshirts'), ('swimsuit', 'Swimsuit', 'Bodysuits & Swimsuits'),
    ('tanktop', 'Tank Top', 'T-Shirts & Tops'), ('undies', 'Underwear', 'Bikini Bottoms & Leggings'),
    ('hoodie', 'Hoodie', 'Hoodies'), ('anklets', 'Anklet', 'Other'), ('apron', 'Apron', 'Other'),
    ('bandana', 'Bandana', 'Masks'), ('bodice', 'Bodice', 'Bras & Bikini Tops'), ('lingerie', 'Lingerie', 'Bras & Bikini Tops'),
    ('wigs', 'Wig', 'Other'), ('lights', 'Light', 'Other'), ('suspenders', 'Suspenders', 'Other'),
    ('towel', 'Towel', 'Other'), ('tagname', 'Name Tag', 'Other'), ('schorns', 'Horns', 'Hats & Caps'),
    ('scupperaccs', 'Upper Accessory', 'Other'), ('scloweraccs', 'Lower Accessory', 'Other'),
    ('scuppergarment', 'Upper Garment', 'Other'), ('camerahelmet', 'Camera Helmet', 'Helmets'),
    ('hairaccessories', 'Hair Accessory', 'Other'), ('ponchos', 'Poncho', 'Jackets & Coats'),
    ('sweater', 'Sweater', 'Sweatshirts'), ('cardigan', 'Cardigan', 'Sweatshirts'), ('blazer', 'Blazer', 'Jackets & Coats'),
    ('leggings', 'Leggings', 'Leggings'), ('sandals', 'Sandals', 'Shoes'), ('sneakers', 'Sneakers', 'Shoes'),
    ('earmuffs', 'Earmuffs', 'Headphones & Earbuds'), ('scarf', 'Scarf', 'Necklaces & Chains'),
    ('bracelet', 'Bracelet', 'Bracelets'), ('basebottoms', 'Base Layer Bottoms', 'Pants'),
    ('basetops', 'Base Layer Top', 'T-Shirts & Tops'), ('earrings', 'Earrings', 'Piercings & Earrings'),
    ('piercing', 'Piercing', 'Piercings & Earrings'),
]
HEADS.sort(key=lambda h: -len(h[0]))
# Style words of the rest of a family name (greedy longest match), with their display form.
WORDS = {w: w.capitalize() for w in '''animal bondage tail novelty tactical military army police sheriff highway patrol
generic officer law base swat motorcross football baseball cycle motor safety firefighter construction fannypack
harness outdoors plate knee high life chemical disposable heat resistant sports work wrap casual uniform woven
shoulder waist leg utility diving dust gas masquerade respirator surgical tape dressing duty scrubs medical scuba
demon crop sling duffel duffle canvas tote clip shower towel over sport strapless lapel no shawl collar frame camera
crewneck turtleneck pullover zip casual cropped sports pencil tube boho halter plunge tankini briefs boxers thong tanga
jammers swimming chain bead choker multi pendant hoop stud drop dangle climbers signet ice biker assort cuff diamond
prison weights bib bustier corset bob lob headlamp
'''.split()}
WORDS.update({'swat': 'SWAT', 'motorcross': 'Motocross', 'fannypack': 'Fanny Pack', 'heatresistant': 'Heat-Resistant',
              'highwaypatrol': 'Highway Patrol', 'kneehigh': 'Knee-High', 'nolapel': 'No-Lapel', 'lifevest': 'Life',
              'law': 'Law Enforcement', 'tape': 'Tape', 'medici': 'Medici', 'generic': '',
              'vneck': 'V-Neck', 'zipneck': 'Zip-Neck', 'longsleeve': 'Long-Sleeve', 'gstring': 'G-String',
              'hipshorts': 'Hip Shorts', 'novak': 'Novak', 'leggings': 'Leggings', 'hivis': 'Hi-Vis', 'offshoulder': 'Off-Shoulder',
              'overalls': 'Overalls', 'neckgaiter': 'Neck Gaiter', 'flipflops': 'Flip-Flops', 'tights': 'Tights', 'blancgiroux': 'Blanc Giroux', 'pussybow': 'Pussy-Bow', 'stethoscope': 'Stethoscope', 'cravat': 'Cravat'})


def _words(s):
    out, i = [], 0
    while i < len(s):
        for j in range(len(s), i, -1):
            if s[i:j] in WORDS:
                if WORDS[s[i:j]]:
                    out.append(WORDS[s[i:j]])
                i = j
                break
        else:
            out.append(s[i:].capitalize())
            break
    return out


def own_family(family):
    """A family without the cutscene / scene / ped prefix the game puts on one character's pieces (cs_monalisa_,
    sc_fast_demon_, u_m_m_tower_able_, player_story000_01_): its last part."""
    return family.rsplit('_', 1)[-1]


def split_family(family):
    """(style words, noun, Wardrobe category) of a family name, without a cs_ / sc_ (cutscene / scene) prefix."""
    f = own_family(family)
    for p, noun, cat in HEADS:
        if f.startswith(p):
            return _words(f[len(p):]), noun, cat
    return _words(f), '', 'Other'


SPECIAL = {'costumeanimal': 'Animal Costume', 'costumebondage': 'Bondage Suit', 'costumetail': 'Costume Tail',
           'masksnovelty': 'Novelty Mask', 'fullbodyscuba': 'Scuba Suit', 'giletlifevest': 'Life Vest',
           'armortorsolaw': 'Police Torso Armor', 'beltattachmentpolice': 'Police Duty Belt',
           'beltattachmentmilitary': 'Military Belt Gear', 'dressuniform': 'Uniform Dress',
           'medicaldressing': 'Medical Dressing', 'fittedshowercap': 'Shower Cap', 'fittedheadlamp': 'Headlamp',
           'tapepasties': 'Tape Pasties', 'towelneck': 'Neck Towel', 'towelshower': 'Shower Towel',
           'lightssports': 'Sports Light', 'suspendersclip': 'Clip Suspenders', 'hattophat': 'Top Hat',
           'hatflatcap': 'Flat Cap', 'fullbodybodysuit': 'Bodysuit', 'fullbodyboilersuit': 'Boilersuit',
           'fullbodyflightsuit': 'Flight Suit', 'fullbodyoveralls': 'Overalls', 'fullbodyromper': 'Romper',
           'fullbodysport': 'Sport Suit', 'pantsleggings': 'Leggings', 'pantsjeans': 'Jeans', 'shortsjeans': 'Jean Shorts'}


def family_name(family):
    f = own_family(family)
    if f in SPECIAL:
        return SPECIAL[f]
    words, noun, _ = split_family(family)
    return ' '.join(words + ([noun] if noun else [])).strip()


def family_category(family):
    return split_family(family)[2]


def family_known(family):
    """Whether the family starts with a known piece noun (its category then comes from the name)."""
    return bool(split_family(family)[1])


def theme_of_family(family):
    """Theme index of a drawable family, or None."""
    f = own_family(family)
    if f == 'masksnovelty':
        return THEMES.index('Novelty Masks')
    if f.startswith('costume') or 'novelty' in f or f == 'masksmasquerade':
        return THEMES.index('Costumes')
    if re.search(r'police|sheriff|highwaypatrol|duty|law$|^badge|^patch', f):
        return THEMES.index('Police & Security Gear')
    if re.search(r'swat|military|tactical|army|^armor(?!.*(motorcross|football))|gunstraps', f):
        return THEMES.index('Tactical & Military Gear')
    if re.search(r'uniform|scrubs|medical|firefighter|safety|construction|^gloves(work|chemical|disposable|heat)|hazmat|helmetsafety', f):
        return THEMES.index('Uniforms & Workwear')
    return None


def piece_name(family, index):
    """'Animal Costume 5' for costumeanimal index 004 (numbered from 1)."""
    return '%s %d' % (family_name(family), int(index) + 1)


if __name__ == '__main__':
    import sys
    for a in sys.argv[1:] or ['costumeanimal', 'armortorsoswat', 'beltattachmentpolice', 'helmettactical',
                              'holsterswaistpolice', 'masksnovelty', 'pantstactical', 'badgehighwaypatrolsheriff']:
        t = theme_of_family(a)
        print(a, '->', family_name(a), '|', family_category(a), '|', THEMES[t] if t is not None else '-')
