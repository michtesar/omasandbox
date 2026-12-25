app := "build/omasandbox"

# List the recipes
default:
    @just --list

# Build into build/
build:
    bin/build

# Build and open the window
run *args: build
    {{app}} {{args}}

# Build and run every test; arguments go to ctest
test *args:
    bin/test {{args}}

# Draw a scene into a picture: just shot volcano /tmp/v.png --ticks 500
shot scene out *args: build
    {{app}} shot {{scene}} {{out}} {{args}}

# Draw the whole window without opening it: just window garden /tmp/w.png --language cs --keys S
window scene out *args: build
    {{app}} window {{scene}} {{out}} {{args}}

# Time every scene that comes with the app
bench: build
    for scene in $({{app}} scenes); do echo "== $scene"; {{app}} bench "$scene"; done

# Look for mistakes in the elements, the translations and the QML
check: build
    {{app}} check
    scripts/i18n-sync.py --check
    /usr/lib/qt6/bin/qmllint --unqualified disable --import disable --missing-property disable src/*.qml

# Bring the translation files in step with the sources
i18n:
    scripts/i18n-sync.py

# Install for this user, launcher entry included
install: build
    cmake --install build --prefix ~/.local

# Remove what `just install` put there
uninstall:
    xargs rm -f < build/install_manifest.txt
