# Generate the Arduino-ESP32 2.x trust bundle from the pinned public CA store.
# Bundle layout: BE uint16 count, then BE uint16 subject length, key length,
# DER subject and DER SubjectPublicKeyInfo, sorted by DER subject.
Import("env")
from pathlib import Path
import re
import struct
import certifi
from cryptography import x509
from cryptography.hazmat.primitives import serialization

pem = Path(certifi.where()).read_bytes()
entries = []
for block in re.findall(rb"-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----", pem, re.S):
    cert = x509.load_pem_x509_certificate(block)
    subject = cert.subject.public_bytes()
    key = cert.public_key().public_bytes(serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo)
    entries.append((subject, key))
entries.sort(key=lambda pair: pair[0])
assert 50 <= len(entries) <= 200, "Unexpected CA count"
bundle = struct.pack(">H", len(entries)) + b"".join(struct.pack(">HH", len(s), len(k)) + s + k for s, k in entries)
target = Path(env.subst("$PROJECT_DIR")) / "data/cert/x509_crt_bundle.bin"
target.parent.mkdir(parents=True, exist_ok=True)
if not target.exists() or target.read_bytes() != bundle:
    target.write_bytes(bundle)
print("CA_BUNDLE_OK count=%d bytes=%d" % (len(entries), len(bundle)))
