# The browser: WebAssembly with Emscripten's SDL2, which is built here once.
FROM emscripten/emsdk:7.0.1@sha256:73aece2e0ab748487945ad117b79fc4d277e9f656e54fc800a9b1a0a6562715b
RUN embuilder build sdl2 \
 && printf 'int main() { return 0; }\n' > /tmp/a.cpp \
 && em++ /tmp/a.cpp -O2 -sUSE_SDL=2 -lidbfs.js -sALLOW_MEMORY_GROWTH -sEXIT_RUNTIME -o /tmp/a.js \
 && rm -f /tmp/a.* && chmod -R a+rwX /emsdk/upstream/emscripten/cache
