#include "omr_fpga_back.h"

#include "ff.h"
#include "omr_cnn_accel.h"
#include "omr_ink.h"
#include "xparameters.h"

#include <string.h>



static uint8_t image[OMR_ACCEL_PIXELS];


static uint32_t crc32(const uint8_t *bytes, unsigned length)
{
    uint32_t crc = UINT32_MAX;
    for (unsigned i = 0; i < length; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
    }
    return ~crc;
}

int omr_fpga_model_load_sd(void)
{
    static omr_accel_model model;
    enum { SIZE = sizeof model.weights + sizeof model.biases + sizeof model.exponents };
    static uint8_t payload[SIZE];
    uint8_t header[12];
    UINT bytes;
    FIL file;

    const FRESULT open = f_open(&file, "0:/OMRCNN.BIN", FA_READ);
    if (open == FR_NO_FILE || open == FR_NO_PATH)
        return 1;
    if (open != FR_OK)
        return -1;
    const int ok = f_size(&file) == sizeof header + SIZE &&
                   f_read(&file, header, sizeof header, &bytes) == FR_OK && bytes == sizeof header &&
                   f_read(&file, payload, SIZE, &bytes) == FR_OK && bytes == SIZE;
    const FRESULT close = f_close(&file);
    if (!ok || close != FR_OK || memcmp(header, "OMRCNN01", 8) != 0)
        return -1;

    uint32_t expected;
    memcpy(&expected, header + 8, sizeof expected);
    if (crc32(payload, SIZE) != expected)
        return -1;
    memcpy(model.weights, payload, sizeof model.weights);
    memcpy(model.biases, payload + sizeof model.weights, sizeof model.biases);
    memcpy(model.exponents, payload + sizeof model.weights + sizeof model.biases, sizeof model.exponents);
    for (unsigned i = 0; i < sizeof model.exponents; ++i) {
        if (model.exponents[i] < -31 || model.exponents[i] > 31)
            return -1;
    }
    return omr_accel_load(XPAR_OMR_CNN_0_BASEADDR, &model);
}

int omr_fpga_read_answer(const uint16_t *frame, const OmrBox *box, char text[4])
{
    text[0] = 0;
    static const unsigned contrast[] = {9,12,14};
    char reading[3][4] = {{0}};
    for (unsigned i=0; i<3; ++i) {
        int groups = omr_prepare_digits_at_contrast(frame,box,contrast[i],image);
        if (!groups && i==0)
            return OMR_BLANK;
        if (groups <= 0)
            continue;
        int length = omr_accel_predict(XPAR_OMR_CNN_0_BASEADDR,image,10000000U,reading[i],NULL);
        if (length < groups) {
            reading[i][0] = 0;
            continue;
        }
        for (unsigned j=0; j<i; ++j) {
            if (strcmp(reading[i],reading[j]) != 0)
                continue;
            strcpy(text,reading[i]);
            int value = 0;
            for (int k=0; k<length; ++k)
                value = value*10 + text[k]-'0';
            return value;
        }
    }
    return OMR_REVIEW;
}
