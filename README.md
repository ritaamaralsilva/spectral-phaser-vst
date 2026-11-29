# SpectralPhaser

Plugin de áudio estéreo VST3/AU em C++17, JUCE e CMake, com DSP portado do
Spectral Phaser Web Audio. Os parâmetros são automatizáveis e guardados pelo host.

## Formatos e plataformas

O VST3 é um formato multiplataforma, suportado por hosts em macOS, Windows e
Linux. O AU (Audio Unit) é um formato da Apple, usado em macOS por hosts como
o Logic Pro. Os dois formatos permitem usar o plugin em diferentes hosts, mas
não implicam que o projeto tenha sido testado em todos esses sistemas.

Atualmente, a configuração e a compilação foram validadas em macOS Apple
Silicon; a compilação noutros sistemas ainda requer validação.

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

Os plugins compilados ficam nestes caminhos, relativos à pasta do projeto:

- VST3: `build/native/SpectralPhaser_artefacts/Release/VST3/SpectralPhaser.vst3`
- AU: `build/native/SpectralPhaser_artefacts/Release/AU/SpectralPhaser.component`

### Instalar e testar no macOS

A instalação não é automática. Fecha o DAW e copia o bundle completo pelo Finder:

1. Para VST3, copia `SpectralPhaser.vst3` para `~/Library/Audio/Plug-Ins/VST3/`.
2. Para AU, copia `SpectralPhaser.component` para `~/Library/Audio/Plug-Ins/Components/`.
3. Abre o DAW, pede uma nova pesquisa de plugins se necessário e adiciona
   **SpectralPhaser** a uma pista estéreo. O Logic Pro utiliza a versão AU.

No Finder, usa **⌘ Shift G** para abrir uma destas pastas; cria-a se não existir.
Depois de cada compilação, copia novamente o bundle e substitui a versão
instalada para testar as alterações.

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

`PluginProcessor` define os parâmetros, o estado APVTS e a integração com o host;
`Source/DSP/SpectralPhaser` contém o DSP independente e `PluginEditor` contém os
controlos e as respetivas attachments. Os parâmetros de
frequência e de rate usam uma escala logarítmica. Shape começa em SINE e Sync
desligado. O estado é serializado como XML binário pelo JUCE.

Por canal, o DSP encadeia três filtros peaking, seis all-pass e feedback interno,
com quatro LFOs e estados independentes. Os controlos são suavizados com constante
temporal de 20 ms e os coeficientes com 12 ms; os seus alvos são atualizados a
cada quatro amostras. A mistura equal-power passa pelo DC blocker, ganho de saída
e soft clip mesmo com Mix a zero; portanto, Mix a zero não é um bypass exato.

Com Sync ativo, o BPM do host determina a divisão mais próxima de Rate; na
ausência de um BPM válido, usa-se 120 BPM. Apenas a frequência é sincronizada,
não a fase do transporte.

### Diferenças face ao Web Audio

- O host JUCE fornece alterações de parâmetros e BPM por bloco neste plugin; o
  worklet original também recebe automação e sinais CV por amostra. Não há
  entradas CV no plugin.
- A atualização dos coeficientes mantém uma contagem contínua entre blocos;
  o worklet reinicia a contagem em cada quantum Web Audio. Coincidem quando os
  quanta são múltiplos de quatro.
- RANDOM e S&H usam um gerador pseudoaleatório nativo independente por LFO e
  canal, em vez de `Math.random()`, pelo que as sequências não são idênticas.
- O DSP é reinicializado em `prepareToPlay`, `reset` e `releaseResources`; os estados
  internos de filtros e LFO não são guardados no estado do host.
- Entradas não finitas são substituídas por silêncio para impedir propagação;
  o processamento dos valores finitos mantém as equações originais.

Os IDs e o version hint dos parâmetros, a ordem das opções de Shape, o bundle ID
`com.spectralphaser.plugin` e os códigos `SpPh`/`SpP1` são identificadores iniciais.
Escolha identificadores de fabricante únicos antes da distribuição; alterá-los após
lançar o plugin pode afetar a compatibilidade das sessões existentes.
