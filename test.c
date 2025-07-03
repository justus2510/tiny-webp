/* #define twp__ENABLE_ASSERTS */
#include "tiny_webp.h"
#include <webp/decode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

static int cmp_bufs(unsigned char *a, unsigned char *b, int width, int height, int a_stride, int b_stride)
{
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int a_val = a[x];
            int b_val = b[x];
            if (a_val != b_val)
                return 0;
        }
        a += a_stride;
        b += b_stride;
    }
    return 1;
}

static int test(char *file)
{
    int ok = 0;
    void *file_data = NULL;
    unsigned char *img_data = NULL;
    unsigned char *libwebp_img_data = NULL;
    WebPDecoderConfig config;
    int twp_width, twp_height, twp_lossless, twp_alpha;

    FILE *f = fopen(file, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    int file_len = ftell(f);
    fseek(f, 0, SEEK_SET);
    file_data = malloc(file_len);
    fread(file_data, 1, file_len, f);
    fclose(f);
    
    if (!WebPInitDecoderConfig(&config)) goto end;
    if (WebPGetFeatures(file_data, file_len, &config.input) != VP8_STATUS_OK) goto end;

    if (config.input.has_animation) {
        // make sure we error on animations
        if (twp_get_info(file, &twp_width, &twp_height, &twp_lossless, &twp_alpha)) goto end;
        if (twp_get_info_from_memory(file_data, file_len, &twp_width, &twp_height, &twp_lossless, &twp_alpha)) goto end;
        if ((img_data = twp_read(file, &twp_width, &twp_height, twp_FORMAT_RGB, 0))) goto end;
        if ((img_data = twp_read_from_memory(file_data, file_len, &twp_width, &twp_height, twp_FORMAT_RGB, 0))) goto end;
        ok = 1;
        goto end;
    }

#define CHECK_INFO \
    if ((config.input.format-1 != twp_lossless) || \
        (config.input.has_alpha != twp_alpha)   || \
        (config.input.width != twp_width)       || \
        (config.input.height != twp_height)) goto end;
    if (!twp_get_info(file, &twp_width, &twp_height, &twp_lossless, &twp_alpha)) goto end;
    CHECK_INFO;
    if (!twp_get_info_from_memory(file_data, file_len, &twp_width, &twp_height, &twp_lossless, &twp_alpha)) goto end;
    CHECK_INFO;
    
    if (!twp_lossless) { // lossless images can't return yuv data
        unsigned char *y, *u, *v, *a;
        int luma_stride, chroma_stride, alpha_stride;

        config.output.colorspace = MODE_YUVA;
        if (WebPDecode(file_data, file_len, &config) != VP8_STATUS_OK) goto end;

        for (int i = 0; i < 2; ++i) {
            img_data = twp_read_from_memory(file_data, file_len, &twp_width, &twp_height, i==0 ? twp_FORMAT_YUV : twp_FORMAT_YUVA, 0);
            if (!img_data) goto end;
            if (twp_width != config.input.width || twp_height != config.input.height) goto end;
            twp_unpack_yuv(img_data, twp_width, twp_height, &y, &u, &v, i==0 ? NULL : &a, &luma_stride, &chroma_stride, i==0 ? NULL : &alpha_stride);
            if (!cmp_bufs(y, config.output.u.YUVA.y, twp_width, twp_height, luma_stride, config.output.u.YUVA.y_stride)) goto end;
            if (!cmp_bufs(u, config.output.u.YUVA.u, (twp_width+1)/2, (twp_height+1)/2, chroma_stride, config.output.u.YUVA.u_stride)) goto end;
            if (!cmp_bufs(v, config.output.u.YUVA.v, (twp_width+1)/2, (twp_height+1)/2, chroma_stride, config.output.u.YUVA.v_stride)) goto end;
            if (i == 1)
                if (!cmp_bufs(a, config.output.u.YUVA.a, twp_width, twp_height, alpha_stride, config.output.u.YUVA.a_stride)) goto end;
            free(img_data); img_data = NULL;
        }

        WebPFreeDecBuffer(&config.output);
    }

    if (twp_lossless) { // yuv to rgb conversion is not the same as in libwebp, so we can't check this
        for (int i = 0; i < 2; ++i) {
            img_data = twp_read_from_memory(file_data, file_len, &twp_width, &twp_height, i==0 ? twp_FORMAT_RGB : twp_FORMAT_RGBA, 0);
            if (!img_data) goto end;
            if (twp_width != config.input.width || twp_height != config.input.height) goto end;
            libwebp_img_data = (i==0 ? WebPDecodeRGB : WebPDecodeRGBA)(file_data, file_len, &twp_width, &twp_height);
            if (!libwebp_img_data) goto end;
            if (memcmp(img_data, libwebp_img_data, twp_width * twp_height * (i==0 ? 3 : 4))) goto end;
            WebPFree(libwebp_img_data); libwebp_img_data = NULL;
            free(img_data); img_data = NULL;
        }
    }

    ok = 1;

end:
    free(file_data);
    free(img_data);
    WebPFreeDecBuffer(&config.output);
    WebPFree(libwebp_img_data);
    return ok;
}

int main(int argc, char **argv)
{
    char files[512][256];
    int num_files = 0;

    if (argc > 1) {
        strcpy(files[num_files++], argv[1]);
    } else {
        char *dirs[] = {"test_imgs", "test_imgs/libwebp-test-data"};
        for (int i = 0; i < (int)(sizeof(dirs)/sizeof(dirs[0])); ++i) {
            DIR *dir = opendir(dirs[i]);
            if (!dir) {
                printf("could not read directory \"%s\"\n", dirs[i]);
                return 1;
            }

            struct dirent *dirent;
            while ((dirent = readdir(dir)) != NULL) {
                if (strstr(dirent->d_name, ".webp"))
                    sprintf(files[num_files++], "%s/%s", dirs[i], dirent->d_name);
            }

            closedir(dir);
        }
    }

    int longest = 0;
    for (int i = 0; i < num_files; ++i) {
        int len = (int)strlen(files[i]);
        if (len > longest)
            longest = len;
    }

    int num_pass = 0;
    int num_fail = 0;
    for (int i = 0; i < num_files; ++i) {
        char *file = files[i];
        printf("%-*s", longest + 5, file);
        fflush(stdout);
        int ok = test(file);
        printf("%s%s\x1B[0m\n", ok ? "\x1B[32m" : "\x1B[31m", ok ? "PASS" : "FAIL");
        if (ok) ++num_pass; else ++num_fail;
    }

    printf("\n\x1B[32m%4i passing\n", num_pass);
    printf("\x1B[31m%4i failing\n\x1B[0m", num_fail);

    return 0;
}

#define twp_IMPLEMENTATION
#include "tiny_webp.h"
