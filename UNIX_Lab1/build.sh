#!/bin/sh

start_dir=$(pwd -P)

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

src_dir=$(dirname "$src")
src_name=$(basename "$src")

src_dir_abs=$(CDPATH= cd "$src_dir" && pwd -P) || {
    echo "Ошибка: не удалось определить каталог исходного файла."
    exit 2
}

src_abs="$src_dir_abs/$src_name"

case "$src" in
    *.c|*.cpp|*.cc|*.cxx)
        output_name=$(sed -n 's|.*//.*Output:[[:space:]]*||p' "$src_abs" |
            sed -n '1p' | sed 's/[[:space:]]*$//')
        ;;
    *.tex)
        output_name=$(sed -n 's|.*%.*Output:[[:space:]]*||p' "$src_abs" |
            sed -n '1p' | sed 's/[[:space:]]*$//')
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
    */*|.|..|-*)
        echo "Ошибка: некорректное имя конечного файла."
        exit 4
        ;;
esac

case "$src" in
    *.tex)
        case "$output_name" in
            *.pdf) ;;
            *)
                echo "Ошибка: конечный файл LaTeX должен иметь расширение .pdf."
                exit 4
                ;;
        esac
        ;;
esac

tmp_dir= 

cleanup() {
    if [ -n "$tmp_dir" ]; then
        rm -rf "$tmp_dir"
    fi
}

trap 'cleanup' 0

trap 'exit 1' HUP INT QUIT ABRT ALRM TERM USR1 USR2 PIPE

tmp_dir=$(mktemp -d "${TMPDIR:-/tmp}/build.XXXXXX") || {
    echo "Ошибка: не удалось создать временный каталог."
    exit 5
}

if ! cd "$tmp_dir"; then
    echo "Ошибка: не удалось перейти во временный каталог."
    exit 5
fi

TMPDIR=$tmp_dir
export TMPDIR

case "$src" in
    *.c)
        if ! command -v cc >/dev/null 2>&1; then
            echo "Ошибка: компилятор C не найден."
            exit 5
        fi

        if ! cc "$src_abs" -o "$output_name"; then
            echo "Ошибка: не удалось скомпилировать файл C."
            exit 6
        fi
        ;;

    *.cpp|*.cc|*.cxx)
        if ! command -v c++ >/dev/null 2>&1; then
            echo "Ошибка: компилятор C++ не найден."
            exit 5
        fi

        if ! c++ "$src_abs" -o "$output_name"; then
            echo "Ошибка: не удалось скомпилировать файл C++."
            exit 6
        fi
        ;;

    *.tex)
        if ! command -v pdflatex >/dev/null 2>&1; then
            echo "Ошибка: компилятор LaTeX не найден."
            exit 5
        fi

        job_name=${output_name%.pdf}

        if ! pdflatex -interaction=nonstopmode -halt-on-error \
            -jobname="$job_name" "$src_abs"; then
            echo "Ошибка: не удалось собрать документ LaTeX."
            exit 6
        fi
        ;;
esac

if [ ! -f "$tmp_dir/$output_name" ]; then
    echo "Ошибка: конечный файл не был создан."
    exit 6
fi

if ! mv "$tmp_dir/$output_name" "$start_dir/$output_name"; then
    echo "Ошибка: не удалось сохранить конечный файл."
    exit 7
fi

echo "Сборка успешно завершена."
echo "Результат: $start_dir/$output_name"

exit 0