/**
 * Software Performance Evaluation - Function Call Instrumentation
 * CSE433/CSE423 - Fall 2025
 *
 * This program instruments C/C++ code to measure function call performance
 * and generates path profiles and event logs.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

#define MAX_FUNCTIONS 50
#define MAX_CALLS 1000
#define MAX_EVENTS 2000
#define MAX_FUNC_NAME 50
#define OUTPUT_FILE "performance_profile.txt"
#define EVENT_LOG_FILE "event_log.txt"

// Structure to store function information
typedef struct {
    char name[MAX_FUNC_NAME];
    int call_count;
    double total_time;
    double start_time;
    int is_active;
    struct timeval start_tv;
} FunctionInfo;

// Structure to store call relationships
typedef struct {
    char caller[MAX_FUNC_NAME];
    char callee[MAX_FUNC_NAME];
    int call_count;
    double total_time;
} CallRelationship;

// Structure to store individual events
typedef struct {
    double timestamp;
    char event_type[20];  // "ENTER", "EXIT", "CALL"
    char function[MAX_FUNC_NAME];
    char related_function[MAX_FUNC_NAME];  // For CALL events: caller, for others: parent
    int depth;
} Event;

// Global performance tracking variables
static FunctionInfo functions[MAX_FUNCTIONS];
static CallRelationship calls[MAX_CALLS];
static Event events[MAX_EVENTS];
static int func_count = 0;
static int call_count = 0;
static int event_count = 0;
static int call_stack[MAX_FUNCTIONS];
static int stack_top = -1;
static double program_start_time = 0.0;

// Performance measurement macros (to be inserted in target code)
#define PERFORMANCE_START() performance_init()
#define PERFORMANCE_END() performance_finalize()

#define FUNCTION_ENTRY(func_name) \
    do { \
        int func_id = get_or_create_function(func_name); \
        log_event("ENTER", func_name, stack_top >= 0 ? functions[call_stack[stack_top]].name : "PROGRAM", stack_top + 1); \
        function_entry(func_id); \
    } while(0)

#define FUNCTION_EXIT(func_name) \
    do { \
        int func_id = get_function_id(func_name); \
        if (func_id >= 0) { \
            log_event("EXIT", func_name, stack_top >= 0 ? functions[call_stack[stack_top]].name : "PROGRAM", stack_top + 1); \
            function_exit(func_id); \
        } \
    } while(0)

#define LOG_CALL(caller_name, callee_name) \
    do { \
        log_event("CALL", callee_name, caller_name, stack_top + 1); \
        log_function_call(caller_name, callee_name); \
    } while(0)

// Helper functions
double get_current_time() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec / 1000000.0;
}

int get_or_create_function(const char* name) {
    for (int i = 0; i < func_count; i++) {
        if (strcmp(functions[i].name, name) == 0) {
            return i;
        }
    }

    if (func_count < MAX_FUNCTIONS) {
        strncpy(functions[func_count].name, name, MAX_FUNC_NAME - 1);
        functions[func_count].name[MAX_FUNC_NAME - 1] = '\0';
        functions[func_count].call_count = 0;
        functions[func_count].total_time = 0.0;
        functions[func_count].is_active = 0;
        return func_count++;
    }

    return -1;
}

int get_function_id(const char* name) {
    for (int i = 0; i < func_count; i++) {
        if (strcmp(functions[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

void log_event(const char* type, const char* func, const char* related, int depth) {
    if (event_count >= MAX_EVENTS) return;

    events[event_count].timestamp = get_current_time() - program_start_time;
    strncpy(events[event_count].event_type, type, 19);
    events[event_count].event_type[19] = '\0';
    strncpy(events[event_count].function, func, MAX_FUNC_NAME - 1);
    events[event_count].function[MAX_FUNC_NAME - 1] = '\0';

    if (related[0] != '\0') {
        strncpy(events[event_count].related_function, related, MAX_FUNC_NAME - 1);
        events[event_count].related_function[MAX_FUNC_NAME - 1] = '\0';
    } else {
        events[event_count].related_function[0] = '\0';
    }

    events[event_count].depth = depth;
    event_count++;
}

void function_entry(int func_id) {
    if (func_id < 0 || func_id >= func_count) return;

    functions[func_id].call_count++;
    functions[func_id].is_active = 1;
    gettimeofday(&functions[func_id].start_tv, NULL);
    functions[func_id].start_time = get_current_time();

    // Push to call stack
    if (stack_top < MAX_FUNCTIONS - 1) {
        call_stack[++stack_top] = func_id;
    }
}

void function_exit(int func_id) {
    if (func_id < 0 || func_id >= func_count || !functions[func_id].is_active) return;

    struct timeval end_tv;
    gettimeofday(&end_tv, NULL);

    double start_sec = functions[func_id].start_tv.tv_sec +
                      functions[func_id].start_tv.tv_usec / 1000000.0;
    double end_sec = end_tv.tv_sec + end_tv.tv_usec / 1000000.0;
    double elapsed = end_sec - start_sec;

    functions[func_id].total_time += elapsed;
    functions[func_id].is_active = 0;

    // Pop from call stack
    if (stack_top >= 0) {
        stack_top--;
    }
}

void log_function_call(const char* caller_name, const char* callee_name) {
    if (call_count >= MAX_CALLS) return;

    // Find existing call relationship
    for (int i = 0; i < call_count; i++) {
        if (strcmp(calls[i].caller, caller_name) == 0 &&
            strcmp(calls[i].callee, callee_name) == 0) {
            calls[i].call_count++;

            // Update time if caller is active
            int caller_id = get_function_id(caller_name);
            if (caller_id >= 0 && functions[caller_id].is_active) {
                double current_time = get_current_time();
                calls[i].total_time += current_time - functions[caller_id].start_time;
            }
            return;
        }
    }

    // Create new call relationship
    strncpy(calls[call_count].caller, caller_name, MAX_FUNC_NAME - 1);
    calls[call_count].caller[MAX_FUNC_NAME - 1] = '\0';
    strncpy(calls[call_count].callee, callee_name, MAX_FUNC_NAME - 1);
    calls[call_count].callee[MAX_FUNC_NAME - 1] = '\0';
    calls[call_count].call_count = 1;
    calls[call_count].total_time = 0.0;

    // Update time if caller is active
    int caller_id = get_function_id(caller_name);
    if (caller_id >= 0 && functions[caller_id].is_active) {
        double current_time = get_current_time();
        calls[call_count].total_time = current_time - functions[caller_id].start_time;
    }

    call_count++;
}

void performance_init() {
    func_count = 0;
    call_count = 0;
    event_count = 0;
    stack_top = -1;
    program_start_time = get_current_time();

    // Initialize all function slots
    for (int i = 0; i < MAX_FUNCTIONS; i++) {
        functions[i].name[0] = '\0';
        functions[i].call_count = 0;
        functions[i].total_time = 0.0;
        functions[i].is_active = 0;
    }

    // Initialize call relationships
    for (int i = 0; i < MAX_CALLS; i++) {
        calls[i].caller[0] = '\0';
        calls[i].callee[0] = '\0';
        calls[i].call_count = 0;
        calls[i].total_time = 0.0;
    }

    printf("Performance measurement initialized.\n");
}

void generate_event_log() {
    FILE* event_file = fopen(EVENT_LOG_FILE, "w");
    if (!event_file) {
        printf("Error: Could not create event log file.\n");
        return;
    }

    // Header
    fprintf(event_file, "======================== FUNCTION CALL EVENT LOG =========================\n\n");
    fprintf(event_file, "Execution started at program time: 0.000000 seconds\n\n");
    fprintf(event_file, "%-15s %-10s %-25s %-25s %-10s\n",
            "Time(s)", "Event", "Function", "Related To", "Depth");
    fprintf(event_file, "%-15s %-10s %-25s %-25s %-10s\n",
            "---------------", "----------", "-------------------------",
            "-------------------------", "----------");

    // Write all events
    for (int i = 0; i < event_count; i++) {
        fprintf(event_file, "%-15.6f %-10s %-25s %-25s %-10d\n",
                events[i].timestamp,
                events[i].event_type,
                events[i].function,
                events[i].related_function,
                events[i].depth);
    }

    // Add call relationship summary
    fprintf(event_file, "\n\n======================== CALL RELATIONSHIP SUMMARY ========================\n\n");
    fprintf(event_file, "%-25s -> %-25s %-10s %-15s\n", "Caller", "Callee", "Count", "Total Time(s)");
    fprintf(event_file, "%-25s -> %-25s %-10s %-15s\n", "-------------------------",
            "-------------------------", "----------", "---------------");

    for (int i = 0; i < call_count; i++) {
        fprintf(event_file, "%-25s -> %-25s %-10d %-15.6f\n",
                calls[i].caller, calls[i].callee, calls[i].call_count, calls[i].total_time);
    }

    // Add execution statistics
    fprintf(event_file, "\n\n======================== EXECUTION STATISTICS ========================\n\n");
    fprintf(event_file, "Total events logged: %d\n", event_count);
    fprintf(event_file, "Total functions executed: %d\n", func_count);
    fprintf(event_file, "Total unique call relationships: %d\n", call_count);

    if (call_count == 0) {
        fprintf(event_file, "\nWARNING: No call relationships were logged!\n");
        fprintf(event_file, "Make sure you are using LOG_CALL(caller, callee) before function calls.\n");
    }

    fclose(event_file);
    printf("Event log saved to: %s\n", EVENT_LOG_FILE);
}

void generate_performance_profile() {
    FILE* profile_file = fopen(OUTPUT_FILE, "w");
    if (!profile_file) {
        printf("Error: Could not create performance profile file.\n");
        return;
    }

    fprintf(profile_file, "========== FUNCTION PERFORMANCE PROFILE ==========\n\n");
    fprintf(profile_file, "%-25s %-12s %-15s %-12s\n",
            "Function Name", "Calls", "Total Time (s)", "Avg Time (s)");
    fprintf(profile_file, "%-25s %-12s %-15s %-12s\n",
            "-------------------------", "------------", "---------------", "------------");

    double total_program_time = 0.0;
    for (int i = 0; i < func_count; i++) {
        double avg_time = functions[i].call_count > 0 ?
                         functions[i].total_time / functions[i].call_count : 0.0;
        fprintf(profile_file, "%-25s %-12d %-15.6f %-12.6f\n",
                functions[i].name, functions[i].call_count,
                functions[i].total_time, avg_time);
        total_program_time += functions[i].total_time;
    }

    fprintf(profile_file, "\n\n========== FUNCTION CALL RELATIONSHIPS ==========\n\n");
    fprintf(profile_file, "%-25s -> %-25s %-12s %-15s\n",
            "Caller", "Callee", "Calls", "Total Time (s)");
    fprintf(profile_file, "%-25s -> %-25s %-12s %-15s\n",
            "-------------------------", "-------------------------",
            "------------", "---------------");

    if (call_count == 0) {
        fprintf(profile_file, "No call relationships were recorded.\n");
        fprintf(profile_file, "Make sure LOG_CALL() macros are placed before function calls.\n");
    } else {
        for (int i = 0; i < call_count; i++) {
            fprintf(profile_file, "%-25s -> %-25s %-12d %-15.6f\n",
                    calls[i].caller, calls[i].callee,
                    calls[i].call_count, calls[i].total_time);
        }
    }

    fprintf(profile_file, "\n\n========== PROGRAM SUMMARY ==========\n");
    fprintf(profile_file, "Total program execution time: %.6f seconds\n", total_program_time);
    fprintf(profile_file, "Total functions instrumented: %d\n", func_count);
    fprintf(profile_file, "Total call relationships logged: %d\n", call_count);
    fprintf(profile_file, "Total events recorded: %d\n", event_count);

    fclose(profile_file);
    printf("Performance profile saved to: %s\n", OUTPUT_FILE);
}

void performance_finalize() {
    // Generate both reports
    generate_event_log();
    generate_performance_profile();

    // Print summary to console
    printf("\n========== PERFORMANCE SUMMARY ==========\n");
    printf("Total functions instrumented: %d\n", func_count);
    printf("Total call relationships logged: %d\n", call_count);
    printf("Total events recorded: %d\n", event_count);

    if (call_count == 0) {
        printf("\n⚠️  WARNING: No call relationships were logged!\n");
        printf("   Make sure LOG_CALL(caller, callee) is used before each function call.\n");
    }

    double total_program_time = 0.0;
    for (int i = 0; i < func_count; i++) {
        total_program_time += functions[i].total_time;
    }
    printf("Total program execution time: %.6f seconds\n", total_program_time);
}

// ============================================================================
// EXAMPLE TARGET PROGRAM WITH INSTRUMENTATION
// ============================================================================

// Example functions to demonstrate instrumentation
void helper_function_1() {
    FUNCTION_ENTRY("helper_function_1");

    // Simulate some work
    for (int i = 0; i < 1000000; i++) {
        volatile int x = i * i;
    }

    FUNCTION_EXIT("helper_function_1");
}

void helper_function_2() {
    FUNCTION_ENTRY("helper_function_2");

    // Simulate some work
    for (int i = 0; i < 500000; i++) {
        volatile double y = i / 3.14159;
    }

    FUNCTION_EXIT("helper_function_2");
}

void process_data() {
    FUNCTION_ENTRY("process_data");

    LOG_CALL("process_data", "helper_function_1");
    helper_function_1();

    LOG_CALL("process_data", "helper_function_2");
    helper_function_2();

    // Simulate some work
    for (int i = 0; i < 2000000; i++) {
        volatile long z = i * i * i;
    }

    FUNCTION_EXIT("process_data");
}

void initialize_system() {
    FUNCTION_ENTRY("initialize_system");

    // Simulate initialization work
    for (int i = 0; i < 1500000; i++) {
        volatile int w = i % 100;
    }

    FUNCTION_EXIT("initialize_system");
}

void main_workflow() {
    FUNCTION_ENTRY("main_workflow");

    LOG_CALL("main_workflow", "initialize_system");
    initialize_system();

    LOG_CALL("main_workflow", "process_data");
    process_data();

    // Some additional work
    for (int i = 0; i < 1000000; i++) {
        volatile int v = i << 2;
    }

    FUNCTION_EXIT("main_workflow");
}

// Main function - Example of how to use the instrumentation
int main() {
    printf("Software Performance Evaluation Example\n");
    printf("======================================\n\n");

    // Initialize performance measurement
    PERFORMANCE_START();

    // Instrumented main function
    FUNCTION_ENTRY("main");

    LOG_CALL("main", "main_workflow");
    main_workflow();

    // Simulate multiple calls to show statistics
    for (int i = 0; i < 2; i++) {
        LOG_CALL("main", "process_data");
        process_data();
    }

    FUNCTION_EXIT("main");

    // Finalize and generate reports
    PERFORMANCE_END();

    printf("\nCheck the generated files:\n");
    printf("1. %s - Detailed event log with timestamps\n", EVENT_LOG_FILE);
    printf("2. %s - Performance metrics and statistics\n", OUTPUT_FILE);

    return 0;
}
