#include <stdio.h>
#include <stdlib.h>

#include "shiplua/native/ship_native_abi.h"

/* SDK v1 (D13): acesso interno sem fingerprint. No init resolve e desvia "Target" (pin igual ao do host),
   "Changed" (pin diferente), "Plain" (listado, não desviável) e um endereço que não veio de resolve_symbol;
   tenta resolver "Unlisted". "report" devolve os status para o teste conferir. */
typedef struct InternalState {
    char report[192];
} InternalState;

static void SHIP_NATIVE_CALL Detour(void) {
}

static ShipNativeStatus SHIP_NATIVE_CALL Report(void* user, const char* request, uint32_t length,
                                                ShipNativeWriteFn write, void* writer) {
    InternalState* state = (InternalState*)user;
    uint32_t count = 0;
    (void)request;
    (void)length;
    while (state->report[count]) ++count;
    return write(writer, state->report, count);
}

static ShipNativeStatus Patch(const ShipNativeRuntime* runtime, const char* name, unsigned* resolved) {
    uintptr_t address = 0;
    void* original = NULL;
    uint64_t patch = 0;
    *resolved = (unsigned)runtime->resolve_symbol(runtime->context, name, &address);
    if (*resolved != SHIP_NATIVE_OK) return 99;
    return runtime->install_patch(runtime->context, address, (void*)Detour, &original, &patch);
}

static ShipNativeStatus SHIP_NATIVE_CALL Init(const ShipNativeRuntime* runtime, void** output) {
    InternalState* state;
    unsigned rt = 0, rc = 0, rp = 0;
    ShipNativeStatus it, ic, ip, iraw, ru;
    uintptr_t unlisted = 0;
    void* original = NULL;
    uint64_t patch = 0;
    if (!runtime || !output || runtime->size < sizeof(ShipNativeRuntime) || runtime->abi_minor < 4) {
        return SHIP_NATIVE_UNSUPPORTED;
    }
    state = (InternalState*)calloc(1, sizeof(InternalState));
    if (!state) return SHIP_NATIVE_FAILURE;
    *output = state;
    it = Patch(runtime, "Target", &rt);
    ic = Patch(runtime, "Changed", &rc);
    ip = Patch(runtime, "Plain", &rp);
    iraw = runtime->install_patch(runtime->context, (uintptr_t)&Detour, (void*)Detour, &original, &patch);
    ru = runtime->resolve_symbol(runtime->context, "Unlisted", &unlisted);
    snprintf(state->report, sizeof(state->report), "target=%u:%u changed=%u:%u plain=%u:%u raw=%u unlisted=%u", rt,
             (unsigned)it, rc, (unsigned)ic, rp, (unsigned)ip, (unsigned)iraw, (unsigned)ru);
    return runtime->register_function(runtime->context, "report", Report, state);
}

static void SHIP_NATIVE_CALL Shutdown(void* instance) {
    free(instance);
}

SHIP_NATIVE_EXPORT const ShipNativeDescriptor* SHIP_NATIVE_CALL ShipNative_Query(void) {
    static const ShipNativeDescriptor descriptor = {
        sizeof(ShipNativeDescriptor), SHIP_NATIVE_ABI_MAJOR, 4u, Init, Shutdown
    };
    return &descriptor;
}
