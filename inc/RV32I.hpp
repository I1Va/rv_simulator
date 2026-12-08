#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include <limits>

namespace rv
{

const static inline std::vector<std::string> reg_names = {
    "zero", "ra", "sp", "gp", "tp", "t0", "t1", "t2",
    "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5",
    "a6", "a7", "s2", "s3", "s4", "s5", "s6", "s7",
    "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6"
};

enum Reg : uint8_t {
    x0 = 0,   x1 = 1,   x2 = 2,   x3 = 3,   x4 = 4,   x5 = 5,   x6 = 6,   x7 = 7,
    x8 = 8,   x9 = 9,   x10 = 10, x11 = 11, x12 = 12, x13 = 13, x14 = 14, x15 = 15,
    x16 = 16, x17 = 17, x18 = 18, x19 = 19, x20 = 20, x21 = 21, x22 = 22, x23 = 23,
    x24 = 24, x25 = 25, x26 = 26, x27 = 27, x28 = 28, x29 = 29, x30 = 30, x31 = 31,

    zero = x0, ra = x1,  sp = x2,  gp = x3,  tp = x4,  t0 = x5,  t1 = x6,  t2 = x7,
    s0   = x8, s1 = x9,  a0 = x10, a1 = x11, a2 = x12, a3 = x13, a4 = x14, a5 = x15,
    a6   = x16, a7 = x17, s2 = x18, s3 = x19, s4 = x20, s5 = x21, s6 = x22, s7 = x23,
    s8   = x24, s9 = x25, s10 = x26, s11 = x27, t3 = x28, t4 = x29, t5 = x30, t6 = x31,

    fp = s0
};

const static inline uint32_t PAGE_SIZE = 0x1000;
inline constexpr unsigned byte_bits = std::numeric_limits<uint8_t>::digits;
inline constexpr unsigned rv32_word_bits = std::numeric_limits<uint32_t>::digits;
inline constexpr int32_t instruction_bytes = sizeof(uint32_t);
inline constexpr unsigned instruction_alignment = instruction_bytes;
inline constexpr unsigned integer_register_count = x31 + 1;
inline constexpr unsigned floating_register_count = 32;
inline constexpr unsigned pc_register_index = integer_register_count;
inline constexpr unsigned shift_amount_mask = rv32_word_bits - 1;
inline constexpr unsigned hex_digits_per_word = sizeof(uint32_t) * 2;
inline constexpr unsigned byte_mask = std::numeric_limits<uint8_t>::max();

inline constexpr uint16_t csr_fflags = 0x001;
inline constexpr uint16_t csr_frm = 0x002;
inline constexpr uint16_t csr_fcsr = 0x003;
inline constexpr unsigned fp_flags_mask = 0x1f;
inline constexpr unsigned fp_rounding_mode_mask = 0x07;
inline constexpr unsigned fp_rounding_mode_shift = 5;
inline constexpr unsigned fp_dynamic_rounding = 7;
inline constexpr unsigned fp_max_static_rounding = 4;
inline constexpr unsigned fp_control_status_mask = fp_flags_mask | (fp_rounding_mode_mask << fp_rounding_mode_shift);

enum : uint32_t {
    syscall_read = 63,
    syscall_write = 64,
    syscall_exit = 93,
};

struct Config {
    std::string elf_path = "";
    std::string init_state_path = "";
    std::string final_state_path = "";
    bool interactive = false;
    bool logs_disabled = false;
    int steps = -1;
};

} // namespace rv
