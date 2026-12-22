#include "console.h"
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "cmd.h"
#include "app.h"

#define LINE_LEN 320
#define OUT_LEN 1100

typedef struct {
    char line[LINE_LEN];
    cmd_reply_fn reply;
    bool *authed;
} cmd_job_t;

static QueueHandle_t s_q;
static bool s_usb_authed = true; /* USB exige acesso fisico: sem PIN */

static void cmd_task(void *arg)
{
    static char out[OUT_LEN];
    cmd_job_t job;
    while (1) {
        if (xQueueReceive(s_q, &job, portMAX_DELAY) != pdTRUE) continue;
        out[0] = 0;
        cmd_exec(job.line, out, sizeof(out), job.authed);
        job.reply(out);
    }
}

bool cmd_queue(const char *line, cmd_reply_fn reply, bool *authed)
{
    if (!s_q) return false;
    cmd_job_t job;
    snprintf(job.line, sizeof(job.line), "%s", line);
    job.reply = reply;
    job.authed = authed;
    return xQueueSend(s_q, &job, 0) == pdTRUE;
}

static void usb_reply(const char *text)
{
    printf("%s\n> ", text);
    fflush(stdout);
}

static void console_task(void *arg)
{
    char line[LINE_LEN];
    size_t n = 0;
    printf("\nCampoNode fw %s - digite 'help'\n> ", CAMPONODE_FW_VERSION);
    fflush(stdout);
    while (1) {
        int ch = fgetc(stdin);
        if (ch == EOF) {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (ch == '\r' || ch == '\n') {
            if (n == 0) continue;
            line[n] = 0;
            n = 0;
            printf("\n");
            app_extend_window(5 * 60 * 1000);
            if (!cmd_queue(line, usb_reply, &s_usb_authed)) usb_reply("ocupado");
        } else if ((ch == 8 || ch == 127) && n > 0) {
            n--;
        } else if (n + 1 < sizeof(line) && ch >= 32) {
            line[n++] = (char)ch;
        }
    }
}

void console_start(void)
{
    if (s_q) return;
    s_q = xQueueCreate(4, sizeof(cmd_job_t));
    xTaskCreate(cmd_task, "cmd", 6144, NULL, 5, NULL);
    xTaskCreate(console_task, "console", 3072, NULL, 4, NULL);
}
