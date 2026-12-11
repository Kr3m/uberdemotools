#!/bin/bash
set -e

BIN_PATH=../UDT_DLL/.bin/lin_lin_gmake_gcc/x64/release
AR_NAME=udt_gui.tar.bz2
AR_PATH=$(pwd)/$AR_NAME
CHG_PATH=$(pwd)/..

rm --force $AR_NAME
tar cvf "$AR_PATH" --bzip2 -p \
	-C "$BIN_PATH" UDT_GUI deja_vu_sans.ttf \
	-C "$CHG_PATH" --xform s:_gui:: changelog_gui.txt
