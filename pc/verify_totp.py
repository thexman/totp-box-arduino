# pip install -r pc/requirements.txt
import argparse
import hashlib

import pyotp

parser = argparse.ArgumentParser(description="Verify a TOTP code for a Base32 secret.")
parser.add_argument("secret", help="Base32 secret")
parser.add_argument("code", help="TOTP code to verify")
parser.add_argument("--interval", type=int, default=30, help="step in seconds, default 30")
parser.add_argument("--digits", type=int, default=6, help="code length, default 6")
args = parser.parse_args()

totp = pyotp.TOTP(
    args.secret,
    digits=args.digits,
    interval=args.interval,
    digest=hashlib.sha1,
)

is_valid = totp.verify(args.code, valid_window=1)
print("code %s is %s" % (args.code, "correct" if is_valid else "incorrect"))
