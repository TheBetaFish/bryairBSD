#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Tests the loader with drivers made for that, so it needs no graphics card.
# CFLAGS can have -fsanitize=address, for example.
cd "$(dirname "$0")" || exit 1
cc=${CC:-cc}
t=$(mktemp -d) || exit 1
trap 'rm -r "${t:?}"' EXIT
flags="-std=c11 -g -Wall -Wextra -Werror -D_GNU_SOURCE $CFLAGS"
shared="-fPIC -shared -fvisibility=hidden"
good=0 bad=0

$cc $flags $shared -Wl,-soname,libvulkan.so.1 -Wl,-Bsymbolic \
    -o "$t/libvulkan.so.1" ../loader.c ../drivers.c ../calls.c -lpthread \
    ${LIBS--ldl} || exit 1
$cc $flags -o "$t/program" program.c "$t/libvulkan.so.1" -lpthread || exit 1

# driver NAME VERSION FLAGS...: makes one, and the file that names it
driver() {
	n=$1 v=$2; shift 2
	$cc $flags $shared "$@" -o "$t/$n.so" driver.c || exit 1
	printf '{ "file_format_version": "1.0.0", "ICD": { %s } }\n' \
	    "\"library_path\": \"./$n.so\", \"api_version\": \"$v\"$extra" \
	    > "$t/$n.json"
}
# run "WANTED" ARGUMENTS...: what the program says with the drivers in $files
run() {
	want=$1; shift
	got=$(env -i PATH="$PATH" LD_LIBRARY_PATH="$t" $how \
	    VK_DRIVER_FILES="$files" "$t/program" "$@" 2>&1)
	if [ $? -eq 0 ] && [ "$got" = "$want" ]; then
		good=$((good + 1))
	else
		bad=$((bad + 1))
		printf 'FAILED: %s\n  wanted: %s\n  got: %s\n' "$what" \
		    "$want" "$got"
	fi
}
told="vulkan: a function was called that the driver doesn't have"
NONE=-9

driver new 1.3.0 -DTYPE=1 -DCARDS=2 &
driver card 1.3.0 -DTYPE=2 -DINTERFACE=5 &
driver cpu 1.3.0 -DTYPE=4 &
driver three 1.0.0 -DTYPE=3 -DINTERFACE=3 -DOLD &
driver two 1.0.0 -DTYPE=3 -DINTERFACE=2 -DOLD &
driver one 1.0.0 -DTYPE=3 -DINTERFACE=1 -DOLD &
driver zero 1.0.0 -DTYPE=3 -DINTERFACE=0 -DOLD &
driver refuse 1.3.0 -DREFUSE &
driver broken 1.3.0 -DBROKEN &
extra=', "is_portability_driver": true' driver part 1.3.0 -DTYPE=0 &
wait

for one in "new|test 1.0, test 1.1; 1 groups" "card|test 2.0; 1 groups" \
    "three|test 3.0; 1 groups" "two|test 3.0; 1 groups" \
    "one|test 3.0; 1 groups" "zero|test 3.0; 1 groups"; do
	what="a driver alone: ${one%%|*}" files=$t/${one%%|*}.json
	run "${one#*|}
$told"
done

what="many drivers, the best cards first"
files=$t/cpu.json:$t/two.json:$t/new.json:$t/refuse.json:$t/broken.json
files=$files:$t/card.json:$t/nothing.json
all="test 2.0, test 1.0, test 1.1, test 3.0, test 4.0; 4 groups
$told"
run "$all"
what="the same one twice" files=$files:$t/cpu.json
run "$all"

what="only drivers that can't be used" files=$t/refuse.json:$t/broken.json
run "" $NONE
what="no driver" files=$t/nothing.json
run "" $NONE
what="a driver that can't do everything, not asked for" files=$t/part.json
run "" $NONE
what="a driver that can't do everything, asked for"
run "test 0.0; 1 groups
$told" 0 all

what="only some" files=$t/cpu.json:$t/two.json:$t/new.json
how="VK_LOADER_DRIVERS_SELECT=c*,n*"
run "test 1.0, test 1.1, test 4.0; 2 groups
$told"
what="not some" how="VK_LOADER_DRIVERS_DISABLE=*w.json,two.json"
run "test 4.0; 1 groups
$told"
what="none" how="VK_LOADER_DRIVERS_DISABLE=~all~"
run "" $NONE
how=

# Broken files, among which one is good
mkdir "$t/d" "$t/d/folder.json"
i=0
while read -r line; do
	i=$((i + 1))
	printf '%s' "$line" > "$t/d/$i.json"
done <<'END'

{
{}
[]
nonsense
{"ICD"
{"ICD":
{"ICD":{
{"ICD":{"library_path"
{"ICD":{"library_path":
{"ICD":{"library_path":"
{"ICD":{"library_path":"./cpu.so
{"ICD":{"library_path":"./cpu.so"
{"ICD":{"library_path":"./cpu.so\
{"ICD":{"library_path":""}}
{"ICD":{"library_path":7}}
{"ICD":{"library_path":["../cpu.so"]}}
{"ICD":["library_path","../cpu.so"]}
{"library_path":"../cpu.so"}
{"other":{"ICD":{"library_path":"../cpu.so"}}}
{"ICD":{"library_path":"/dev/null"}}
{"ICD":{"library_path":"../nothing.so"}}
{"ICD":{"library_path":"libc.so.6"}}
{"ICD":{"library_path":"../libvulkan.so.1"}}
{"ICD":{"library_path":"../cpu.so","library_arch":"16"}}
{"ICD":{"library_path":"../cpu.so",,}}
END
head -c 100000 /dev/zero | tr '\0' '[' > "$t/d/deep.json"
awk 'BEGIN { printf "{\"ICD\":{\"library_path\":\"/"
    for (i = 0; i < 20000; i++) printf "x"; print "\"}}" }' > "$t/d/long.json"
printf '{\n\t"x": [1, {"ICD": {}}, "\\"", null, -1.5e3],\n\t"ICD" : {\n%s' \
    '"api_version":"1.3.1", "a":{}, "library_path" : "..\/cpu.so"}, "y":[]}' \
    > "$t/d/good.json"
what="a folder with broken files" files=$t/d
run "test 4.0; 1 groups
$told"

# Where they're found without being told
files=
mkdir -p "$t/h/.config/vulkan/icd.d" "$t/h/.local/share/vulkan/icd.d" \
    "$t/s/vulkan/icd.d"
sed "s|\./|$t/|" "$t/cpu.json" > "$t/h/.config/vulkan/icd.d/a.json"
sed "s|\./|$t/|" "$t/new.json" > "$t/h/.local/share/vulkan/icd.d/b.json"
sed "s|\./|$t/|" "$t/card.json" > "$t/s/vulkan/icd.d/c.json"
sed "s|\./|$t/|" "$t/card.json" > "$t/s/vulkan/icd.d/c.txt"
what="installed" how="HOME=$t/h XDG_DATA_DIRS=/nowhere::$t/s"
how="$how XDG_CONFIG_DIRS=/nowhere"
run "test 2.0, test 1.0, test 1.1, test 4.0; 3 groups
$told"
what="one more" how="$how VK_ADD_DRIVER_FILES=$t/two.json"
run "test 2.0, test 1.0, test 1.1, test 3.0, test 4.0; 4 groups
$told"

echo "$good good, $bad bad"
[ "$bad" -eq 0 ]
