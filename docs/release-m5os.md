# M5OS 用 Release（v0.6.0）

CI は StopWatch / CoreS3 と旧ランチャーをビルド・サイズ検査するだけ。書き込み権限、タグからの公開、Release への添付はない。
正式公開はレビュー済みの下記 3 ファイルについて個別承認後に行う。旧 .bin や CI 出力と混ぜない。

| ファイル | バイト | SHA-256 |
|---|---:|---|
| companion-stopwatch.elf | 1587076 | `a44fbd62cc83bd02cd173e70f6110f736462daf6917c962d98f85aca5cefdb5f` |
| companion-cores3.elf | 1586768 | `95678f9ac47deeb733168363ad3910a23a62df939ee8dfcd8c3d5183837ef4ce` |

- コンパニオンのビルド入力: `ad21c1166fb7cc224ea59fd826ad015cc95fa884`。パッケージ基準 `07d8ca7d1285c0cb3c0d5cdf1df6ca3c095d3ccd` との差分は README とパッカーのみで、機器コードは同じ。
- M5BootLoader のビルド入力: `2e6467ccedf2fb2a8f72a2bdd20d2ba23b2fd281`。この checkout から `tools/build_apps.sh companion <companion checkout> stopwatch <elf dir>` と `tools/build_apps.sh companion <companion checkout> cores3 <elf dir>`。通常の M5OS 用ビルドであり、無保存動作の特別版ではない。
- v0.6.0 の出力を確認した後、`python3 tools/package_m5os.py --version 0.6.0 --elf-dir <elf dir> --out <新規出力ディレクトリ>`。上表と各 ELF のサイズ・SHA-256、manifest 内の `elf.stopwatch` と `elf.cores3` が一致すること。出力にはその 2 本と `manifest.json` 以外が無いこと。

CoreS3 は対応する M5OS の SD 経路を使う。StopWatch の内蔵 FAT・設定・OS への書き込みはこの配布手順の対象外。
StopWatch 向けの通常 ELF を無保存経路へそのまま流用しない。信頼済みバイナリ、無保存動作、および OS の復帰を別途実機で検証してから機器の目録で利用する。
