# Text Editor

The window title shows the document name and marks unsaved edits.
Opening a second tab reveals the tab bar. Choose **View → Always Show Tab Bar**
to keep it visible with one document. **View → Show Status Bar** exposes
the encoding selector and document position. These preferences apply to
open windows without reloading their documents.

## Dependencies

tilanux-toolkit, ICU and PCRE2; GoogleTest for the tests.

```shell
sudo apt install cmake libicu-dev libpcre2-dev libgtest-dev
```

## Build

```shell
mkdir build
cd build
cmake -DCMAKE_INSTALL_PREFIX:PATH=/usr ..
make
```

## Install

```shell
sudo make install
```

## Tests

```shell
cmake -DBUILD_TESTING=ON ..
make
ctest
```

## License

BSD-3-Clause; see [LICENSE](LICENSE).
