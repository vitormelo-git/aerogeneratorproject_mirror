# Relatório do projeto do aerogerador (LaTeX modular)

Fonte em LaTeX do relatório parcial "Software para Sistema de Controle de Pás e Nacela de um Aerogerador" (SEL0375).

## Estrutura

- `Main.tex`: preâmbulo, cabeçalho institucional e inclusão dos capítulos.
- `Capitulos/`: um arquivo por etapa do projeto.
  - `analise_necessidades.tex`: Seções 1 a 3 (análise de necessidades, estudo da viabilidade e análise econômica).
  - `analise_requisitos.tex`: Seção 4 (ERS: requisitos funcionais e não funcionais).
  - `diagrama_fluxo_dados.tex`: Seção 5 (DFD de nível 0 e de nível 1).
  - `dicionario_dados.tex`, `especificacao_processos.tex`, `diagrama_entidade_relacionamento.tex`, `codificacao_memorial.tex`, `estrategias_testes.tex`, `documentacao_falhas.tex`: capítulos das próximas etapas, ainda vazios. Para incluir um deles, descomente o `\input` correspondente em `Main.tex`.
- `bib.tex`: referências bibliográficas.
- `images/`: logos e diagramas (`DFD0.png`: contexto; `DFD1.png`: nível 1).

## Compilação

Use pdfLaTeX e compile duas vezes (ou `latexmk -pdf Main.tex`). No Overleaf, envie a pasta inteira e defina `Main.tex` como documento principal.
