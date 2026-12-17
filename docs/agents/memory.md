# Memória e recursos

Nell gera C. Considere as regras de duração, cópia, ponteiros e comportamento indefinido de C e examine o C gerado quando houver dúvida. Não há ownership automático verificado. Cópias de structs copiam campos por valor e ponteiros internos continuam apontando para os mesmos dados. Uma variável `let` que contém ponteiro não torna necessariamente imutável o objeto apontado, como demonstra `tests/92_mutating_methods/`.

`alloc(T, quantidade)` gera alocação zerada com `calloc`. `new Struct(...)` gera alocação com `malloc` e copia o valor inicializado. Ambos podem falhar e devem ser verificados. `import "stdlib"` fornece `malloc`, `calloc`, `realloc` e `free`. Libere alocações uma vez, inclusive em caminhos de erro. A semântica de `realloc` exige manter o ponteiro anterior quando a realocação falha. Não libere variáveis locais, literais, ponteiros emprestados ou memória por uma função incompatível com o alocador.

Variáveis locais deixam de existir ao sair do escopo. Não retorne ponteiros para elas. Variáveis globais duram enquanto o programa executa. Inicialize valores antes de lê-los, valide ponteiros e controle limites manualmente. Índices fora dos limites, uso após liberação, dupla liberação, ponteiros desalinhados e casts incompatíveis podem causar comportamento indefinido. Literais de string são emitidos como `char *`, mas não devem ser modificados nem liberados.

Não dependa da destruição automática mencionada em `language.md`. Libere explicitamente recursos externos segundo a API que os criou. Na fronteira C, documente se cada ponteiro é emprestado ou transferido, a duração esperada e a função de liberação. Handles copiados podem compartilhar o mesmo recurso, de modo que cópias não devem ser liberadas separadamente sem suporte explícito.

Consulte `tests/59_stdlib_alloc_sizeof/input.nell`, `tests/83_new_struct/input.nell` e `transpiler/codegen.c`. O exemplo `examples/screensaver/screensaver.nell` usa `for 0..5` em arrays de cinco elementos. Como o limite é inclusivo, não copie esse trecho.
