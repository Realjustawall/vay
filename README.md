<div align="center">
  <img src=".github/vay-banner.webp" width="100%" alt="VAY wordmark and angular lime-green emblem on a black grid" />

  <p><strong>A programming language and compiler for building interactive apps.</strong></p>
  <p>Web · Windows · Linux · Android</p>

  <p>
    <a href="#quick-start"><img alt="Quick start" src="https://img.shields.io/badge/Quick%20start-CBFF28?style=for-the-badge"></a>
    <a href="VAY/spec/grammar.md"><img alt="Language reference" src="https://img.shields.io/badge/Language%20reference-252B35?style=for-the-badge"></a>
    <a href="VAY/examples/"><img alt="Examples" src="https://img.shields.io/badge/Examples-252B35?style=for-the-badge"></a>
    <a href="README-fa.md"><img alt="Persian README" src="https://img.shields.io/badge/Persian%20README-252B35?style=for-the-badge"></a>
  </p>

  <p><strong>0.23.0</strong> · In active development · <a href="LICENSE">MIT</a></p>
</div>

## VAY 0.23 resources

[Compiler, plugins and databases](VAY/docs/CORE.md) · [Language and theme reference](VAY/docs/REFERENCE.md) · [Canvas](VAY/docs/CANVAS.md) · [Native builds](VAY/docs/NATIVE-BUILDS.md)

## Quick start

Install **Node.js 24** and npm, then build your first app from source.

~~~sh
git clone https://github.com/Realjustawall/vay.git
cd vay/VAY
npm ci
node cli.mjs init app.vay
node cli.mjs check app.vay --policy strict
node cli.mjs build app.vay --target web --policy strict
~~~

Open `dist/app.html` to try the starter counter. For a local preview with a stable browser origin, run `node cli.mjs run app.vay --policy strict`.

Save this program as `hello.vay` to display a message.

~~~text
@A.T{"Hello, world!"}
~~~

## What you can build

- Author interactive interfaces with components, styles, animation and browser scripts.
- Compile a `.vay` program to HTML, or package supported apps with [Windows and Android hosts](VAY/README.md#build-for-windows). Authored browser scripts require the web target.
- Represent a program as source text, compiled `.vayb` binary or model tokens.

The [project specification](VAY/docs/specification/VAY_PROJECT.md) covers companion files, project layouts and migration from earlier formats.

## File extensions

| Extension | Used for |
| --- | --- |
| `.vay` | Applications and components |
| `.vayc` | Styles |
| `.vays` | Scripts |
| `.vaya` | Animation |
| `.vaylib` | Component libraries |
| `.vayjslib` | JavaScript libraries |
| `.vayb` | Compiled binaries |

## Explore the source

| Start here | What's inside |
| --- | --- |
| [Compiler and runtime](VAY/) | CLI, compiler, React runtime, native hosts and tests |
| [Examples](VAY/examples/) | Counter, stock ledger, navigation and more |
| [Spindle](Spindle/) | Audio-player example with component, style, script and motion source |
| [Compiler guide](VAY/README.md) | Build targets, tooling and feature guides |
| [Verification status](VAY/STATUS.md) | Test results and platform coverage |

Run `npm test` from `VAY/` to verify the source.

## Build the example player

[Spindle](Spindle/) is a sample audio player. After installing dependencies, run these commands from `VAY/`.

~~~sh
cd ../Spindle
node ../VAY/cli.mjs check spindle.vay --policy strict
node ../VAY/cli.mjs build spindle.vay --target web --policy strict
~~~

Open `Spindle/dist/spindle.html` to try the web build.

## License

VAY is available under the [MIT License](LICENSE). Bundled third-party assets carry their own notices.
