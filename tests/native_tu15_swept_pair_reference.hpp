// Used inside each test's authenticated reference namespace.
static void run_2e22a0(ObservedWorldState &);
static void run_2e22b0(ObservedWorldState &);
static void run_3037c0(ObservedWorldState &);
static void run_3037f0(ObservedWorldState &);
static void run_2e42a0(ObservedWorldState &);
static void run_306750(ObservedWorldState &);
static void run_306790(ObservedWorldState &);
static void run_2e8d20(ObservedWorldState &);
static __m128 oracle_add_ss(__m128 x, __m128 y) {
    asm volatile("addss %1,%0" : "+x"(x) : "x"(y) : "memory");
    return x;
}
static bool swept_dispatch(ObservedWorldState &s, Word target) {
    switch (target) {
    case 0x2e5da0: run_2e22a0(s); break;
    case 0x2e5db0: run_2e22b0(s); break;
    case 0x3077c0: run_3037c0(s); break;
    case 0x3077f0: run_3037f0(s); break;
    case 0x2e7d90: run_2e42a0(s); break;
    case 0x306750: run_306750(s); break;
    case 0x306790: run_306790(s); break;
    default: return false;
    }
    return true;
}
