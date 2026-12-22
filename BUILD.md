# Compilação local da versão 0.7.1

O pacote da release é para Windows x64. A compilação usa PowerShell, Python 3, Visual Studio 2022 Build Tools com LLVM, CMake, Ninja e o SDK 10.0.22621.0.

## Dependências

Prepare estas pastas ao lado do repositório.

- `../source` com [vcop3-recomp](https://github.com/KG2G/vcop3-recomp/tree/4a7eccad6f551da9173f8167754dcb698152b7ef).
- `../kit` com [Chimera](https://github.com/ToolAssisted-run/chimera/tree/5a6fd7f1584a10dc4ead4df0f5e06d3562d80660) e seus submódulos, inclusive miniBox e glad.
- `../zydis` com Zydis e Zycore.
- `../vcop3-recomp/work/fs/vc3.xbe` gerado localmente pela instalação do recomp com seus arquivos do jogo. O recompilador verifica a versão pelo hash.
- `../roms` com `vcop3.zip` e `gdx-0003b.chd` para os testes.

Dentro do repositório, coloque os fontes das dependências em `build/deps` nas pastas `SDL3-3.4.0`, `stb`, `smaa` e `libchdr`. A versão de libchdr usada inclui lzma-25.01, miniz-3.1.1 e zstd-1.5.7. Coloque o cabeçalho gerado pelo CMake do recomp em `build/native/smaa/smaa_hlsl.inc` e os cabeçalhos do glad em `build/gl/include`.

## Gerar e testar

Execute na raiz do repositório.

```powershell
python -m pip install --target build/standalone/deps ziglang==0.13.0
./recompile.ps1
. ./bridge/env.ps1
python standalone/build.py
ninja -f build/standalone/port.ninja -j 6 core
python standalone/package.py build/standalone/VC3.chimeraCore
python standalone/test.py 3000 300
python standalone/states.py 2225
```

O segundo teste usa o projeto criado pelo primeiro. Ambos usam o Chimera Nightly de 12/12/2026 (414da0c9). O código gerado a partir do XBE fica em `build/generated`. Os dados do jogo ficam fora do repositório.
