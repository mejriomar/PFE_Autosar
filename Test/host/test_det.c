#include "utest.h"
#include "Det.h"
#include "stm32c5xx.h"

extern uint32 SchM_Test_Primask;
extern uint32 SchM_Test_MaskCount;

static int           hook_calls;
static Det_EntryType hook_last;

static void test_hook(const Det_EntryType *e)
{
    hook_calls++;
    hook_last = *e;
}

static void test_empty_after_init(void)
{
    Det_EntryType e;

    Stub_ResetAll();
    Det_Init(NULL_PTR);
    CHECK_EQ(Det_GetStoredCount(), 0U);
    CHECK_EQ(Det_GetTotalCount(), 0U);
    CHECK_EQ(Det_GetLastError(&e), E_NOT_OK);
}

static void test_report_and_read_back(void)
{
    Det_EntryType e;

    Det_Init(NULL_PTR);
    CHECK_EQ(Det_ReportError(120U, 0U, 0x01U, 0x0AU), E_OK);
    CHECK_EQ(Det_GetStoredCount(), 1U);
    CHECK_EQ(Det_GetLastError(&e), E_OK);
    CHECK_EQ(e.ModuleId, 120U);
    CHECK_EQ(e.InstanceId, 0U);
    CHECK_EQ(e.ApiId, 0x01U);
    CHECK_EQ(e.ErrorId, 0x0AU);
}

static void test_ring_buffer_keeps_latest(void)
{
    Det_EntryType e;
    uint8 i;

    Det_Init(NULL_PTR);
    for (i = 0U; i < (uint8)(DET_BUFFER_SIZE + 3U); i++)
    {
        (void)Det_ReportError(1U, 0U, 0U, i);
    }
    CHECK_EQ(Det_GetStoredCount(), DET_BUFFER_SIZE);
    CHECK_EQ(Det_GetTotalCount(), DET_BUFFER_SIZE + 3U);
    CHECK_EQ(Det_GetEntry(0U, &e), E_OK);          /* oldest kept */
    CHECK_EQ(e.ErrorId, 3U);
    CHECK_EQ(Det_GetLastError(&e), E_OK);          /* newest */
    CHECK_EQ(e.ErrorId, DET_BUFFER_SIZE + 2U);
}

static void test_get_entry_bounds(void)
{
    Det_EntryType e;

    Det_Init(NULL_PTR);
    (void)Det_ReportError(1U, 0U, 0U, 1U);
    CHECK_EQ(Det_GetEntry(1U, &e), E_NOT_OK);       /* index >= stored */
    CHECK_EQ(Det_GetEntry(0U, NULL_PTR), E_NOT_OK); /* NULL pointer */
}

static void test_hook_called(void)
{
    Det_Init(NULL_PTR);
    Det_SetHook(test_hook);
    hook_calls = 0;
    (void)Det_ReportError(124U, 0U, 0x00U, 0x10U);
    CHECK_EQ(hook_calls, 1);
    CHECK_EQ(hook_last.ModuleId, 124U);
    CHECK_EQ(hook_last.ErrorId, 0x10U);
    Det_SetHook(0);
}

static uint16 rt_last_module;
static Std_ReturnType rt_hook(uint16 m, uint8 i, uint8 a, uint8 e)
{
    (void)i; (void)a; (void)e;
    rt_last_module = m;
    return E_NOT_OK;
}
static int err_hook_calls;
static Std_ReturnType err_hook(uint16 m, uint8 i, uint8 a, uint8 e)
{
    (void)m; (void)i; (void)a; (void)e;
    err_hook_calls++;
    (void)Det_ReportError(99U, 0U, 0U, 0U);     /* re-entrant report */
    return E_OK;
}

static void test_sws_hooks_runtime_and_recursion(void)
{
    uint8 n;

    Det_Init(NULL_PTR);
    Det_Start();
    CHECK_EQ(Det_AddErrorHook(err_hook), E_OK);
    CHECK_EQ(Det_AddErrorHook(0), E_NOT_OK);
    CHECK_EQ(Det_AddRuntimeErrorHook(rt_hook), E_OK);

    err_hook_calls = 0;
    CHECK_EQ(Det_ReportError(5U, 0U, 1U, 2U), E_OK);
    CHECK_EQ(err_hook_calls, 1);                    /* nested report did not re-enter the hook */
    CHECK_EQ(Det_GetStoredCount(), 2U);             /* but both were stored */

    CHECK_EQ(Det_ReportRuntimeError(7U, 0U, 1U, 3U), E_NOT_OK);   /* callout return value */
    CHECK_EQ(rt_last_module, 7U);

    for (n = 0U; n < DET_MAX_HOOKS; n++)
    {
        (void)Det_AddErrorHook(err_hook);
    }
    CHECK_EQ(Det_AddErrorHook(err_hook), E_NOT_OK); /* list full */
}

static void test_critical_section_released(void)
{
    Stub_ResetAll();
    Det_Init(NULL_PTR);
    (void)Det_ReportError(1U, 0U, 0U, 1U);
    CHECK(SchM_Test_MaskCount > 0U);       /* the ring buffer was protected   */
    CHECK_EQ(SchM_Test_Primask, 0U);       /* and interrupts are unmasked now */
}

int main(void)
{
    RUN(test_empty_after_init);
    RUN(test_report_and_read_back);
    RUN(test_ring_buffer_keeps_latest);
    RUN(test_get_entry_bounds);
    RUN(test_hook_called);
    RUN(test_sws_hooks_runtime_and_recursion);
    RUN(test_critical_section_released);
    return UT_RESULT();
}
