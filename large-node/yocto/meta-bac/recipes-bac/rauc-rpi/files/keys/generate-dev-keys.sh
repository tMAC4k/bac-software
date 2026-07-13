#!/bin/sh
# Generate DEV-ONLY RAUC signing keys for the BAC CM5 OTA (issue #83).
#
# These keys are gitignored and MUST NOT be committed. Run this once before
# building the image or the update bundle. PRODUCTION signing uses a separate,
# securely managed key that never lives in this repo.
#
#   ca.key.pem  -> RAUC bundle signing key   (PRIVATE, ECC P-256)
#   ca.cert.pem -> signing certificate       (public, self-signed, 10y)
#   keyring.pem -> trusted keyring installed to /etc/rauc/keyring.pem
#
# Usage: ./generate-dev-keys.sh [-f]   (-f overwrites existing keys)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
META=$(cd "$HERE/../../../.." && pwd)
KEYRING_DIR="$META/recipes-core/rauc/files"

KEY="$HERE/ca.key.pem"
CERT="$HERE/ca.cert.pem"
KEYRING="$KEYRING_DIR/keyring.pem"

if [ -f "$KEY" ] && [ "$1" != "-f" ]; then
  echo "Dev keys already present in $HERE (use -f to regenerate). Nothing to do."
  exit 0
fi

echo "Generating DEV RAUC ECC P-256 keypair (valid 10 years)..."
openssl ecparam -name prime256v1 -genkey -noout -out "$KEY"
openssl req -new -x509 -key "$KEY" -out "$CERT" -days 3650 \
  -subj "/O=BAC CubeSat/CN=BAC CM5 RAUC dev"
chmod 600 "$KEY"
mkdir -p "$KEYRING_DIR"
cp "$CERT" "$KEYRING"
echo "Done (all gitignored):"
echo "  signing key : $KEY"
echo "  certificate : $CERT"
echo "  keyring     : $KEYRING"
