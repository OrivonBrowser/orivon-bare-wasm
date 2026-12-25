# What the examples share. Each is run in an empty folder, with the kit's bin/ on PATH and orivon-setup run:
#   bash <kit>/examples/<name>.sh
# It downloads pinned releases, builds them with the kit, installs libraries into ./deps and leaves the programs in their
# source folders. Run them with wasix-run.
set -eu
command -v orivon-cc > /dev/null || { echo "$(basename "$0"): put the kit's bin/ on PATH" >&2; exit 1; }
KIT=$(dirname "$(dirname "$(command -v orivon-cc)")")
export ORIVON_PREFIX=${ORIVON_PREFIX:-$PWD/deps}
JOBS=${JOBS:-2}
# fetch <folder> <url> <sha256>: the archive, checked and unpacked into <folder>, once.
fetch () {
	local folder=$1 file=dl/${2##*/}
	mkdir -p dl "$folder"
	if [ ! -f "$file" ]; then
		curl -fsSL --retry 3 -o "$file.part" "$2" || { echo "$(basename "$0"): could not fetch $2" >&2; exit 1; }
		mv "$file.part" "$file"
	fi
	echo "$3  $file" | { if command -v sha256sum > /dev/null; then sha256sum -c -; else shasum -a 256 -c -; fi; } > /dev/null
	[ -f "$folder/.unpacked" ] || { tar -xf "$file" -C "$folder" --strip-components=1 && touch "$folder/.unpacked"; }
}
ubuntu=http://archive.ubuntu.com/ubuntu/pool/main
