# Interface translations

Each row in interface.txt has the English key followed by Simplified Chinese, Korean, Japanese, Czech and French. Keep printf arguments in order. The generator expands repeated controller hints from their action names. Russian uses src/russian.inc. Patch and project names are shown as authored.

The shipped SDL atlas includes IBM Plex and rasterized Noto Sans CJK glyphs. It works offline and on both renderers. To rebuild with Pillow, run `python3 tools/atlas.py NotoSansCJKjp-Regular.otf NotoSansCJKsc-Regular.otf`. Commit the atlas and both generated C includes together. The original OpenType faces are in the [Noto CJK Sans distribution](https://github.com/notofonts/noto-cjk/tree/main/Sans/OTF).

| Face | Source SHA-256 |
| --- | --- |
| Japanese | 68a3fc98800b2a27b371f2fb79991daf3633bd89309d4ffaa6946fd587f375b5 |
| Simplified Chinese | 2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b |
