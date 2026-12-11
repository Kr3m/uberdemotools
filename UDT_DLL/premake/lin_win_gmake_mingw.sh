#!/bin/bash
set -e

source "$(dirname "$0")/helpers/pick_functions.sh"

# Needs the packages g++-mingw-w64-x86-64 and, for running the tests, wine.
UDT_TOOLCHAIN=lin_win_gmake_mingw

Generate() {
	./premake5 gmake --preset=$UDT_TOOLCHAIN
}

Test() {
	PickTarget
	pushd ../.bin/$UDT_TOOLCHAIN/x64/$UDT_TARGET
	wine ./tests.exe
	UDT_TEMP="$(mktemp -d)"
	wine ./gui_tests.exe ../../../../../demo_files "$UDT_TEMP"
	rm -r "$UDT_TEMP"
	popd
}

Compile() {
	PickTarget
	PickClean
	UDT_CONFIG="$UDT_TARGET"_x64
	echo Selected config: $UDT_CONFIG
	# UDT_JOBS = max(core_count - 2, 1)
	UDT_JOBS="$(( (n = $(nproc) - 2) > 1 ? n : 1 ))"
	UDT_OPTIONS="--jobs=$UDT_JOBS config=$UDT_CONFIG"

	pushd ../.build/$UDT_TOOLCHAIN
	if [[ "$UDT_CLEAN" -eq 1 ]]; then
		make clean $UDT_OPTIONS
	fi
	make all $UDT_OPTIONS
	popd
}

action=""
if [[ -z "$action" ]]; then
	echo "Which action?"
	echo "G: Generate"
	echo "C: Compile"
	echo "T: Test"
	read -r -p "> " action
fi

case "${action,,}" in
	g) Generate ;;
	c) Compile ;;
	t) Test ;;
	*)
		echo "Invalid choice: '$action'" >&2
		exit 1
		;;
esac
