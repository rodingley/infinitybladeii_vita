#!/usr/bin/env python3
"""make send_data: puts the game's own files from the player's IPA on the Vita
over VitaShell's FTP, unchanged, read straight out of the IPA (nothing is
unpacked on the Mac). Only what the iPhone version reads goes:

  - every file its tables of contents (IPhoneTOC*.txt, one per language) list;
  - the rest of CookedIPhone (the textures are in its three .tfc files);
  - the game's code (SwordGame) and Info.plist, the music (*.mp3), the movies
    (*.m4v) and the iPhone pictures the code names.

The iPad-only pictures, the icons and the code signature stay behind. A file
already on the Vita at the same size is skipped, so it carries on where it
stopped when run again. It never deletes anything.

  python3 send_data.py <IPA> <Vita IP> <folder on the Vita for the .app>
  python3 send_data.py <IPA> --card <folder on the card for the .app>

--card writes to the Vita's memory card in the Mac's card reader (much
faster than FTP): the card is the drive under /Volumes holding the Vita's
app and data folders. Finish with vitaeject, as every time the card has
been in the Mac.
"""
import ftplib
import glob
import os
import shutil
import sys
import time
import zipfile

APP = 'Payload/SwordGame.app/'
EXTRA = ['SwordGame', 'Info.plist', 'Startup.m4v', 'Startup_Long.m4v', 'Logo.m4v', 'IB2_Prison_Open_cine.m4v',
         'Default.png', 'Default-568h@2x.png', 'Default-Landscape.png', 'Startup.png', 'MapLoad.png', 'BlackSquare.png']


def wanted(z):
    names = {i.filename: i for i in z.infolist() if not i.is_dir()}
    out = set()
    for n in names:
        if n.startswith(APP + 'IPhoneTOC') and n.endswith('.txt'):
            out.add(n)
            for line in z.read(n).decode('latin-1').splitlines():
                parts = line.split()
                if len(parts) < 4:
                    continue
                p = parts[3].replace('\\', '/')
                p = p[3:] if p.startswith('../') else p        # ..\SwordGame\X and ..\Engine\X
                p = p[len('SwordGame/'):] if p.startswith('SwordGame/') else p
                if APP + p in names:
                    out.add(APP + p)
    for n in names:
        rel = n[len(APP):]
        if n.startswith(APP + 'CookedIPhone/') or (n.startswith(APP) and '/' not in rel and
                                                    (rel.endswith('.mp3') or rel in EXTRA)):
            out.add(n)
    return [names[n] for n in sorted(out)]


class Vita:
    def __init__(self, ip, root):
        self.ip, self.root = ip, root.strip('/')
        self.listing = {}
        self.connect()

    def connect(self):
        self.ftp = ftplib.FTP()
        self.ftp.connect(self.ip, 1337, timeout=60)
        self.ftp.login()
        self.ftp.voidcmd('TYPE I')
        self.listing = {}

    def go(self, folder):
        """into the folder (made when missing), one step at a time as curl does"""
        self.ftp.cwd('/')
        for seg in folder.split('/'):
            if not seg:
                continue
            try:
                self.ftp.cwd(seg)
            except ftplib.error_perm:
                self.ftp.mkd(seg)
                self.ftp.cwd(seg)

    def sizes(self, folder):
        if folder not in self.listing:
            self.go(folder)
            lines = []
            self.ftp.retrlines('LIST', lines.append)
            got = {}
            for l in lines:  # "-rw-rw-rw- 1 user group SIZE Mon DD HH:MM NAME" (the name can hold spaces)
                f = l.split(None, 8)
                if len(f) == 9 and f[0].startswith('-'):
                    got[f[8]] = int(f[4])
            self.listing[folder] = got
        return self.listing[folder]

    def put(self, folder, name, src, size):
        self.go(folder)
        self.ftp.storbinary('STOR ' + name, src, 65536)
        self.listing.pop(folder, None)
        got = self.sizes(folder).get(name)
        if got != size:
            raise IOError(f'the Vita has {name} at {got} bytes, the IPA {size}')


class Card:
    """the Vita's memory card in the Mac: the same calls as Vita, on files"""
    def __init__(self, root):
        self.root = root

    def sizes(self, folder):
        d = os.path.join(self.root, folder)
        if not os.path.isdir(d):
            return {}
        return {n: os.path.getsize(os.path.join(d, n)) for n in os.listdir(d)
                if os.path.isfile(os.path.join(d, n)) and not n.startswith('._')}

    def put(self, folder, name, src, size):
        d = os.path.join(self.root, folder)
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, name), 'wb') as out:
            shutil.copyfileobj(src, out, 1 << 20)
        got = os.path.getsize(os.path.join(d, name))
        if got != size:
            raise IOError(f'the card has {name} at {got} bytes, the IPA {size}')

    def connect(self):
        pass


def find_card(volumes='/Volumes'):
    """the one drive that holds the Vita's app and data folders"""
    found = [v for v in sorted(glob.glob(os.path.join(volumes, '*')))
             if os.path.isdir(os.path.join(v, 'app')) and os.path.isdir(os.path.join(v, 'data'))]
    if len(found) != 1:
        sys.exit('No Vita memory card in the Mac (a drive with app and data folders).' if not found else
                 'More than one drive looks like a Vita card: ' + ', '.join(found) + '. Take out the others.')
    return found[0]


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    ipa, ip, root = sys.argv[1:]
    z = zipfile.ZipFile(ipa)
    files = wanted(z)
    total = sum(i.file_size for i in files)
    if ip == '--card':
        card = find_card()
        root = root.split(':', 1)[-1]  # ux0:/data/... is data/... on the card
        print(f'{len(files)} files, {total / 1e6:.1f} MB for the card at {card}')
        v = Card(card)
    else:
        print(f'{len(files)} files, {total / 1e6:.1f} MB for the Vita')
        v = Vita(ip, root)
    done = sent = 0
    t0 = time.time()
    for k, i in enumerate(files, 1):
        rel = i.filename[len(APP):]
        folder = root.strip('/') + ('/' + os.path.dirname(rel) if '/' in rel else '')
        name = os.path.basename(rel)
        for attempt in range(3):
            try:
                if v.sizes(folder).get(name) != i.file_size:
                    with z.open(i) as src:
                        v.put(folder, name, src, i.file_size)
                    sent += i.file_size
                break
            except (OSError, EOFError, ftplib.Error) as e:
                if attempt == 2:
                    sys.exit(f'stopped at {rel}: {e}\nCheck the card (or VitaShell\'s FTP is on), then run it again '
                             f'(it carries on from here).')
                print(f'  {rel}: {e}; trying again')
                time.sleep(3)
                v.connect()
        done += i.file_size
        rate = sent / max(time.time() - t0, 1)
        left = (total - done) / rate / 60 if sent and rate else 0
        print(f'[{k}/{len(files)}] {done / 1e6:.1f}/{total / 1e6:.1f} MB {rel}'
              + (f'  (about {left:.0f} min left)' if sent else ''))
    print(f'All {len(files)} files are on the Vita ({sent / 1e6:.1f} MB sent this time).')
    if ip == '--card':
        print('Now run vitaeject, then put the card back in the Vita.')


if __name__ == '__main__':
    main()
