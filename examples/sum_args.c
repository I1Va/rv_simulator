extern long write(int fd, const char *data, long len);

enum {
    operand_count = 2,
    usage_error = 2,
    decimal_base = 10,
    max_output_digits = 2,
    stdout_fd = 1,
};

int main(int argc, char **argv) {
    int sum = 0;
    if (argc != operand_count + 1) {
        return usage_error;
    }

    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (arg[0] < '0' || arg[0] > '9' || arg[1] != '\0') {
            return usage_error;
        }
        sum += arg[0] - '0';
    }

    char output[max_output_digits + 1];
    int length = 0;
    int ones = sum;
    if (sum >= decimal_base) {
        output[length++] = '1';
        ones -= decimal_base;
    }
    output[length++] = '0' + ones;
    output[length++] = '\n';
    write(stdout_fd, output, length);
    return sum;
}
