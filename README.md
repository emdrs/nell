# Nell

Nell transpila arquivos `.nell` para C e pode compilar o programa resultante. Este guia cobre a compilação do compilador, os testes e os exemplos.

## Requisitos

- Um compilador C acessível como `cc` (por exemplo, Clang ou GCC).
- Bash para executar a suíte de testes.

## Compilar Nell

Na raiz do repositório, execute:

```sh
./build.sh
```

O executável será criado em `build/nell`. Para ver as opções disponíveis:

```sh
./build/nell --help
```

O compilador C pode ser selecionado pela variável `CC`; flags adicionais podem ser passadas em `CFLAGS`:

```sh
CC=clang CFLAGS='-std=c11 -O2' ./build.sh
```

Para escolher o compilador C dentro do próprio arquivo Nell, configure-o em um bloco `#run` com `api.set_compiler`. Por exemplo, para usar o GCC:

```nell
#run {
    api.set_compiler("gcc")
}

func main() -> int {
    return 0
}
```

## Executar os testes

Na raiz do repositório:

```sh
./tests/run.sh
```

O script recompila `build/nell` e executa os casos em `tests/`, comparando o C gerado ou verificando os diagnósticos esperados. O comando retorna código diferente de zero se algum caso falhar.

## Adicionar Nell ao `PATH`

Para disponibilizar o compilador apenas no terminal atual, adicione o diretório `build` do repositório ao `PATH`:

```sh
export PATH="$PWD/build:$PATH"
nell --help
```

Para disponibilizá-lo em novos terminais, adicione a linha de `export` ao arquivo de inicialização do seu shell (por exemplo, `~/.zshrc` no zsh ou `~/.bashrc` no Bash), usando o caminho absoluto do repositório. Exemplo:

```sh
export PATH="/caminho/para/nell/build:$PATH"
```

Abra um novo terminal ou carregue novamente o arquivo de inicialização. Como `build/nell` é gerado por `build.sh`, repita a compilação após atualizar o código do compilador.

## Compilar e executar exemplos

O argumento `-o` informa o caminho do executável gerado. Por exemplo:

```sh
./build/nell examples/pong.nell -o pong.out
./pong.out
```

Alguns exemplos demonstram recursos de Raylib ou RayUI e podem depender de bibliotecas, frameworks ou do ambiente gráfico. Consulte `docs/agents/raylib.md` e `examples/templates/raylib/README.md` para esses casos.

Para gerar apenas C, use uma saída com extensão `.c` ou a opção `--emit-c`:

```sh
./build/nell examples/presentation/12_bloco_c.nell -o build/12_bloco_c.c
cc build/12_bloco_c.c -o build/12_bloco_c
./build/12_bloco_c
```

