extern long write(int fd, const char *data, long len);

int main(int argc, char **argv) {
    int sum = 0;
    if (argc != 3) {
        return 2;
    }

    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (arg[0] < '0' || arg[0] > '9' || arg[1] != '\0') {
            return 2;
        }
        sum += arg[0] - '0';
    }

    char output[3];
    int length = 0;
    int ones = sum;
    if (sum >= 10) {
        output[length++] = '1';
        ones -= 10;
    }
    output[length++] = '0' + ones;
    output[length++] = '\n';
    write(1, output, length);
    return sum;
}
