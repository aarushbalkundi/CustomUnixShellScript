if [ -z "$1" ]; then
    echo "Usage: bash run_manual.sh 2.30"
    exit 1
fi

awk -v test="# $1" '
    $0 == test { found=1; next }
    /^# / && found { exit }
    found { print }
' manual_tests.txt | ./myshell

echo
