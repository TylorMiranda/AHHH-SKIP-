"""Writes AHH_SKIP.esp: one start-enabled quest and one message. No vanilla records are edited."""
import struct, sys

HEDR_VERSION, FORM_VERSION = 1.70, 44
QUEST, PROMPT = 0x01000800, 0x01000801          # 01 = this plugin, after Skyrim.esm
MQ101, OPENING_SCENE = 0x0003372B, 0x000BECD4   # Skyrim.esm

def sub(sig, data): return sig + struct.pack('<H', len(data)) + data
def z(s): return s.encode() + b'\0'
def w(s): return struct.pack('<H', len(s)) + s.encode()
def rec(sig, fid, data, flags=0):
    return sig + struct.pack('<IIIIHH', len(data), flags, fid, 0, FORM_VERSION, 0) + data
def grup(sig, body): return b'GRUP' + struct.pack('<I4sIII', len(body) + 24, sig, 0, 0, 0) + body
def obj(name, fid): return w(name) + struct.pack('<BBHhI', 1, 1, 0, -1, fid)

props = [obj('MQ101', MQ101), obj('OpeningScene', OPENING_SCENE), obj('SkipPrompt', PROMPT)]
vmad = (struct.pack('<HHH', 5, 2, 1) + w('ESHI_Controller') + struct.pack('<BH', 0, len(props))
        + b''.join(props) + struct.pack('<bH', 2, 0) + w('') + struct.pack('<H', 0))
quest = (sub(b'EDID', z('ESHI_ControllerQuest')) + sub(b'VMAD', vmad) + sub(b'FULL', z('AHHH SKIP!'))
         + sub(b'DNAM', struct.pack('<HBBII', 0x0001 | 0x0010 | 0x0100, 0, 0, 0, 0))
         + sub(b'NEXT', b'') + sub(b'ANAM', struct.pack('<I', 0)))
prompt = (sub(b'EDID', z('ESHI_SkipPrompt')) + sub(b'DESC', z('Press Enter to skip the carriage ride.'))
          + sub(b'INAM', struct.pack('<I', 0)) + sub(b'DNAM', struct.pack('<I', 0))
          + sub(b'TNAM', struct.pack('<I', 6)))
body = grup(b'MESG', rec(b'MESG', PROMPT, prompt)) + grup(b'QUST', rec(b'QUST', QUEST, quest))
head = (sub(b'HEDR', struct.pack('<fiI', HEDR_VERSION, 4, 0x802)) + sub(b'CNAM', z('TylorMiranda'))
        + sub(b'MAST', z('Skyrim.esm')) + sub(b'DATA', struct.pack('<Q', 0)))
out = sys.argv[1] if len(sys.argv) > 1 else 'AHH_SKIP.esp'
open(out, 'wb').write(rec(b'TES4', 0, head, 0x200) + body)
print('wrote', out)
