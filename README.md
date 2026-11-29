# SpectralPhaser

Infraestrutura inicial de um plugin de áudio estéreo VST3/AU em C++17, JUCE e CMake.
O processamento é exclusivamente passthrough: os parâmetros são automatizáveis e
guardados pelo host, mas ainda não alteram o som.

## Requisitos

- macOS com Xcode ou Command Line Tools, CMake 3.22+ e Ninja
- JUCE em `../JUCE`, relativamente a esta pasta (incluindo os submódulos necessários)
- Um host compatível com VST3 ou Audio Units

O projeto integra o JUCE com `add_subdirectory`; não utiliza Projucer. Os builds
são nativos para a arquitetura escolhida pelo CMake; em Apple Silicon, executar
as ferramentas nativamente produz um build arm64.
Se o JUCE estiver noutro local, indique-o na configuração com
`-DSPECTRALPHASER_JUCE_PATH=/caminho/para/JUCE`.

## Compilar

Na pasta do projeto:

```sh
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSPECTRALPHASER_JUCE_PATH="$PWD/../JUCE"
cmake --build build/native --target SpectralPhaser_VST3 SpectralPhaser_AU
```

Os bundles ficam em `build/native/SpectralPhaser_artefacts/Release/VST3/` e
`build/native/SpectralPhaser_artefacts/Release/AU/`. A instalação no sistema não é
automática; para testar, copie os bundles para as pastas de plugins do utilizador
ou configure o host para os encontrar.

Se estiver a utilizar uma cópia do JUCE noutro local, substitua o caminho no
comando de configuração. O CMake guarda esse caminho na cache de `build/native`.
Ao mudar de cópia do JUCE, use uma pasta de build nova para evitar conflitos
com a cache do JUCE.
O VS Code está configurado para usar a mesma pasta `build/native` e a base de
comandos de compilação gerada pelo CMake para o IntelliSense.

Para executar os testes do processador:

```sh
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSPECTRALPHASER_JUCE_PATH="$PWD/../JUCE" -DSPECTRALPHASER_BUILD_TESTS=ON
cmake --build build/native --target SpectralPhaserTests
ctest --test-dir build/native --output-on-failure
```

## Arquitetura e compatibilidade

`PluginProcessor` define os parâmetros, o estado APVTS e o processamento de áudio;
`PluginEditor` contém os controlos e as respetivas attachments. Os parâmetros de
frequência e de rate usam uma escala logarítmica. Shape começa em SINE e Sync
desligado. O estado é serializado como XML binário pelo JUCE.

Os IDs e o version hint dos parâmetros, a ordem das opções de Shape, o bundle ID
`com.spectralphaser.plugin` e os códigos `SpPh`/`SpP1` são identificadores iniciais.
Escolha identificadores de fabricante únicos antes da distribuição; alterá-los após
lançar o plugin pode afetar a compatibilidade das sessões existentes.
