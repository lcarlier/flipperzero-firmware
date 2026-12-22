#include <furi_hal_crypto.h>

/* This host-only adapter does not verify signatures; it lets desktop startup continue. */
bool furi_hal_crypto_enclave_verify(uint8_t* keys_nb, uint8_t* valid_keys_nb) {
    if(keys_nb) *keys_nb = 0;
    if(valid_keys_nb) *valid_keys_nb = 0;
    return true;
}
