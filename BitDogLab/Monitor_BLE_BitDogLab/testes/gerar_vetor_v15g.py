"""Valida APPCONFIRM com chave e nonces sinteticos. Requer cryptography."""
import hmac
import struct
from cryptography.hazmat.primitives.ciphers.aead import AESCCM

key, phone, watch = (bytes(range(i, i + 16)) for i in (0, 16, 32))
def digest(k, msg):
    return hmac.digest(k, msg, 'sha256')

prk = digest(phone + watch, key)
t1 = digest(prk, b'miwear-auth\x01')
t2 = digest(prk, t1 + b'miwear-auth\x02')
tx = t1[16:]
nonce = t2[4:8] + bytes(8)
companion = bytes.fromhex('080115') + struct.pack('<f', 33.0) + bytes.fromhex(
    '1a09426974446f674c616220e0012a025553')
proof = digest(tx, phone + watch)
sealed = AESCCM(tx, tag_length=4).encrypt(nonce, companion, None)
assert AESCCM(tx, tag_length=4).decrypt(nonce, sealed, None) == companion
inner = b'\x0a\x20' + proof + b'\x12' + bytes([len(sealed)]) + sealed
auth = b'\x82\x02' + bytes([len(inner)]) + inner
payload = b'\x01\x01\x08\x01\x10\x1b\x1a' + bytes([len(auth)]) + auth
assert len(payload) == 76
print('CompanionDevice:', companion.hex())
print('APPCONFIRM:', payload.hex())
# Confere o vetor usado pelo teste C, sem usar dados da pulseira.
from pathlib import Path
assert payload.hex() in Path(__file__).with_name('teste_xiaomi.c').read_text()
print('OK - vetor independente coincide com o teste C')
