#!/usr/bin/env python3
"""Writes certs.h: the root certificates of the few servers we talk to (Discord, GitHub) and their usual replacements."""
import hashlib, os, re, ssl, subprocess, urllib.request
WANT = ["GTS Root R1", "GTS Root R4", "ISRG Root X1", "ISRG Root X2", "USERTrust ECC Certification Authority",
        "USERTrust RSA Certification Authority", "DigiCert Global Root G2", "Sectigo Public Server Authentication Root E46", "Sectigo Public Server Authentication Root R46"]
out, seen = [], set()
for pem in re.findall(r"-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----\n", open("/etc/ssl/certs/ca-certificates.crt").read(), re.S):
    name = subprocess.run(["openssl", "x509", "-noout", "-subject", "-nameopt", "multiline"], input=pem, text=True, capture_output=True).stdout
    cn = re.search(r"commonName\s*= (.*)", name)
    if cn and cn[1] in WANT and cn[1] not in seen: seen.add(cn[1]); out.append((cn[1], pem))
# Discord's chain still ends at this old root, which Linux no longer lists. Checked by its published fingerprint.
der = urllib.request.urlopen("https://i.pki.goog/gsr1.crt", timeout=20).read()
assert hashlib.sha256(der).hexdigest() == "ebd41040e4bb3ec742c9e381d31ef2a41a48b6685c96e7cef3c1df6cd4331c99"
out.append(("GlobalSign Root CA", ssl.DER_cert_to_PEM_cert(der)))
assert seen == set(WANT), set(WANT) - seen
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "certs.h"), "w") as f:
    f.write("// Public root certificates. Made by make_certs.py.\n#pragma once\nstatic const char CERTS[] =\n")
    for cn, pem in out: f.write(f"    // {cn}\n" + "".join(f'    "{l}\\n"\n' for l in pem.splitlines()))
    f.write("    ;\n")
print(len(out), "certificates")
