#!/bin/sh
# Builds Trezena on Ubuntu 22.04+ or Debian 12+. Run from the source folder:
#   sh contrib/trezena/install.sh
set -e
cd "$(dirname "$0")/../.."
sudo apt-get update || echo "Warning: some package sources failed to update; continuing."
sudo apt-get install -y build-essential libtool autoconf automake pkg-config bsdmainutils python3 \
  libevent-dev libboost-dev libsqlite3-dev libfmt-dev libssl-dev
./autogen.sh
./configure --enable-sse2 --without-gui --without-bdb --disable-tests --disable-bench --disable-fuzz-binary \
  --without-miniupnpc --without-natpmp --disable-man CXXFLAGS="-O2 -g0"
make -j"$(nproc)"
echo "Done. The programs are in src/: trezenad and trezena-cli"
