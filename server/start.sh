#!/bin/sh
# picks the program for this processor. In the container it starts as root only to copy the program out of the shared folder
# (a NAS often removes the execute permission from extracted files), then it goes on as a user without rights
cd "$(dirname "$0")" || exit 1
case $(uname -m) in
    x86_64) a=amd64 ;;
    aarch64) a=arm64 ;;
    armv7*|armv8l) a=arm ;;
    *) echo "processore non previsto: $(uname -m)"; exit 1 ;;
esac
p=./bin/cps2opennet-server-$a; o="-listen 0.0.0.0:${PORT:-7100} -rooms ${ROOMS:-200}"
if [ "$(id -u)" = 0 ] && [ -d /run/cps2opennet ]; then
    cp "$p" /run/cps2opennet/server && chmod 755 /run/cps2opennet/server || { echo "non riesco a leggere $p"; exit 1; }
    exec su -s /bin/sh nobody -c "exec /run/cps2opennet/server $o"
fi
exec "$p" $o
