# Build a bounded PEM root store from the pinned certifi distribution.
# Use normal mbedTLS chain validation instead of Arduino 2.x bundle callback.
Import("env")
from pathlib import Path
import re
import certifi
from cryptography import x509
from cryptography.x509.oid import NameOID
from cryptography.hazmat.primitives import serialization

prefixes = ("GTS Root R", "GlobalSign Root", "GlobalSign ECC Root",
            "ISRG Root X", "SSL.com Root Certification Authority",
            "SSL.com TLS", "USERTrust ", "Sectigo Public Server Authentication Root",
            "DigiCert Global Root", "DigiCert Trusted Root G4")
roots = {}
for block in re.findall(rb"-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----", Path(certifi.where()).read_bytes(), re.S):
    cert = x509.load_pem_x509_certificate(block)
    names = cert.subject.get_attributes_for_oid(NameOID.COMMON_NAME)
    if not names:
        continue
    name = names[0].value
    if cert.subject == cert.issuer and name.startswith(prefixes):
        roots[name] = cert.public_bytes(serialization.Encoding.PEM).decode("ascii")
for required in ("GTS Root R1", "GTS Root R4", "ISRG Root X1", "ISRG Root X2"):
    assert required in roots, "Missing expected root: " + required
pem = "".join(roots[n] for n in sorted(roots))
assert 4 <= len(roots) <= 40 and len(pem) <= 65536
out = Path(env.subst("$PROJECT_DIR")) / "include/generated_aprs_roots.h"
weather_pem = "".join(roots[n] for n in ("ISRG Root X1", "ISRG Root X2"))
content = '#pragma once\nstatic const char aprsRootsPem[] = R"PEM(' + pem + ')PEM";\nstatic const char weatherRootsPem[] = R"PEM(' + weather_pem + ')PEM";\n'
if not out.exists() or out.read_text() != content:
    out.write_text(content)
print("APRS_PEM_ROOTS_OK", len(roots), len(pem))
