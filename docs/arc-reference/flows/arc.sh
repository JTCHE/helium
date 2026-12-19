# usage: arc.sh <outfile.png> [mac commands...]
OUT=$1; shift
ssh -o BatchMode=yes mac 'export PATH=/opt/homebrew/bin:$PATH; '"$*"'; sleep 0.8; screencapture -x /tmp/s.png; sips -Z 1800 /tmp/s.png --out /tmp/s2.png >/dev/null' && scp -q mac:/tmp/s2.png "$OUT"
