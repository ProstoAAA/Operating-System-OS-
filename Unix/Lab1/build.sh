#!/bin/sh

if [ "$#" -ne 1 ]; then
    echo "Ошибка: укажите исходный файл."
    echo "Использование: $0 <source_file>"
    exit 1
fi

src=$1

if [ ! -f "$src" ]; then
    echo "Ошибка: исходный файл не найден: $src"
    exit 2
fi

if [ ! -r "$src" ]; then
    echo "Ошибка: нет прав на чтение файла: $src"
    exit 2
fi

case "$src" in
    *.c|*.cpp|*.cc|*.cxx)
        output_name=$(sed -n 's|^[[:space:]]*//[[:space:]]*Output:[[:space:]]*||p' "$src" | sed -n '1p')
        ;;
    *.tex)
        output_name=$(sed -n 's|^[[:space:]]*%[[:space:]]*Output:[[:space:]]*||p' "$src" | sed -n '1p')
        ;;
    *)
        echo "Ошибка: неподдерживаемый тип исходного файла."
        exit 3
        ;;
esac

if [ -z "$output_name" ]; then
    echo "Ошибка: комментарий Output: не найден."
    exit 4
fi

case "$output_name" in
    */*|.|..)
        echo "Ошибка: некорректное имя конечного файла."
        exit 4
        ;;
esac

src_dir=$(dirname "$src")

tmp_dir=$(mktemp -d "${TMPDIR:-/tmp}/build.XXXXXX") || {
    echo "Ошибка: не удалось создать временный каталог."
    exit 5
}

cleanup() {
    rm -rf "$tmp_dir"
}

trap 'cleanup' 0
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 131' QUIT
trap 'exit 141' PIPE
trap 'exit 143' TERM

TMPDIR=$tmp_dir
export TMPDIR

case "$src" in
    *.c)
        compiler=cc
        if ! command -v "$compiler" >/dev/null 2>&1; then
            echo "Ошибка: компилятор C не найден."
            exit 5
        fi

        if ! "$compiler" -o "$tmp_dir/$output_name" "$src"; then
            echo "Ошибка: не удалось скомпилировать файл C."
            exit 6
        fi
        ;;

    *.cpp|*.cc|*.cxx)
        compiler=c++
        if ! command -v "$compiler" >/dev/null 2>&1; then
            echo "Ошибка: компилятор C++ не найден."
            exit 5
        fi

        if ! "$compiler" -o "$tmp_dir/$output_name" "$src"; then
            echo "Ошибка: не удалось скомпилировать файл C++."
            exit 6
        fi
        ;;

    *.tex)
        if ! command -v pdflatex >/dev/null 2>&1; then
            echo "Ошибка: компилятор LaTeX не найден."
            exit 5
        fi

        case "$output_name" in
            *.pdf)
                job_name=${output_name%.pdf}
                ;;
            *)
                echo "Ошибка: конечный файл LaTeX должен иметь расширение .pdf."
                exit 4
                ;;
        esac

        if ! pdflatex -interaction=nonstopmode -halt-on-error \
            -output-directory="$tmp_dir" \
            -jobname="$job_name" "$src"; then
            echo "Ошибка: не удалось собрать документ LaTeX."
            exit 6
        fi
        ;;
esac

if [ ! -f "$tmp_dir/$output_name" ]; then
    echo "Ошибка: конечный файл не был создан."
    exit 6
fi

if ! mv "$tmp_dir/$output_name" "$src_dir/$output_name"; then
    echo "Ошибка: не удалось сохранить конечный файл."
    exit 7
fi

echo "Сборка успешно завершена."
echo "Результат: $src_dir/$output_name"

exit 0
