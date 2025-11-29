/* parking_nuklear.c
   Pure C parking system GUI using Nuklear + SDL2 + OpenGL
   Save as parking_nuklear.c

   Requirements:
   - SDL2 dev
   - OpenGL
   - nuklear.h and nuklear_sdl_gl2.h in include path or same folder

   Compile (example):
   gcc parking_nuklear.c -o parking `sdl2-config --cflags --libs` -lGL -lm -ldl -pthread
*/

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#include "nuklear.h"
#include "nuklear_sdl_gl2.h"

#include <SDL2/SDL.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* --- Data structures (from your C code, cleaned up) --- */

struct node {
    char vehicle_number[50];
    char Vehicle_type[20];
    int Emergency;
    int Washing;
    int Repair;
    int Air;
    int customer_id;
    long long mobile;
    char name[50];
    time_t entry;
    struct node *next;
};

struct node2 {
    char number[50];
    char type[20];
    int duration;
    int amount;
    struct node2 *next;
};

/* Global lists */
static struct node *head = NULL;
static struct node *tail = NULL;
static struct node *temp_node = NULL;
static struct node *prev_node = NULL;

static struct node2 *top = NULL;
static struct node2 *temp_hist = NULL;

static int NetRevenue = 0;

/* Settings */
static char password[50] = "mriirs123";
static int bike = 20;
static int car = 50;
static int washing = 100;
static int repair = 200;
static int air = 0;
static int capacity = 100;

/* --- Utility functions --- */

static int admin_auth(const char *pass) {
    return strcmp(pass, password) == 0;
}

static int count_parked() {
    int cnt = 0;
    struct node *t = head;
    while (t) { cnt++; t = t->next; }
    return cnt;
}

static int already_parked(const char *vehno) {
    struct node *t = head;
    while (t) {
        if (strcmp(t->vehicle_number, vehno) == 0) return 1;
        t = t->next;
    }
    return 0;
}

/* Park function (returns 0 on fail, 1 on success) */
static int do_park(const char *veh_no, const char *vtype, const char *cust_name,
                   long long mobile, int emergency, int wash, int rep, int airsrv, int *out_id) {
    if (count_parked() >= capacity) return 0;
    if (already_parked(veh_no)) return 0;
    struct node *n = (struct node*)malloc(sizeof(struct node));
    if (!n) return 0;
    memset(n,0,sizeof(*n));
    strncpy(n->vehicle_number, veh_no, sizeof(n->vehicle_number)-1);
    strncpy(n->Vehicle_type, vtype, sizeof(n->Vehicle_type)-1);
    strncpy(n->name, cust_name, sizeof(n->name)-1);
    n->mobile = mobile;
    n->Emergency = emergency;
    n->Washing = wash;
    n->Repair = rep;
    n->Air = airsrv;
    n->entry = time(NULL);
    /* generate customer id */
    int max = 99999, min = 10000;
    n->customer_id = rand() % (max - min + 1) + min;
    n->next = NULL;
    if (!head) { head = tail = n; }
    else { tail->next = n; tail = n; }
    if (out_id) *out_id = n->customer_id;
    return 1;
}

/* Remove by id: returns 1 if removed, 0 if not found. Also returns total_charge and fills receipt info */
static int do_remove(int id, int *out_total, char *out_name, long long *out_mobile, char *out_vehicle, char *out_vtype, int *out_hours) {
    struct node *t = head;
    struct node *p = NULL;
    while (t) {
        if (t->customer_id == id) {
            time_t exitTime = time(NULL);
            double hoursParked = difftime(exitTime, t->entry) / 3600.0;
            int hours = (int)hoursParked;
            if (hours == 0) hours = 1;
            int parkingfee = 0;
            if (strcmp(t->Vehicle_type, "Bike") == 0) parkingfee = hours * bike;
            else parkingfee = hours * car;
            int Service_Charge = 0;
            if (t->Washing) Service_Charge += washing;
            if (t->Repair) Service_Charge += repair;
            if (t->Air) Service_Charge += air;
            int total_charge = parkingfee + Service_Charge;
            NetRevenue += total_charge;
            /* push into history stack */
            struct node2 *h = (struct node2*)malloc(sizeof(struct node2));
            if (h) {
                strncpy(h->number, t->vehicle_number, sizeof(h->number)-1);
                strncpy(h->type, t->Vehicle_type, sizeof(h->type)-1);
                h->duration = hours;
                h->amount = total_charge;
                h->next = top;
                top = h;
            }
            /* copy out receipt */
            if (out_total) *out_total = total_charge;
            if (out_name) strncpy(out_name, t->name, 49);
            if (out_mobile) *out_mobile = t->mobile;
            if (out_vehicle) strncpy(out_vehicle, t->vehicle_number, 49);
            if (out_vtype) strncpy(out_vtype, t->Vehicle_type, 19);
            if (out_hours) *out_hours = hours;
            /* remove node */
            if (!p) head = t->next;
            else p->next = t->next;
            if (t == tail) tail = p;
            free(t);
            return 1;
        }
        p = t;
        t = t->next;
    }
    return 0;
}

/* Reset system */
static void do_reset() {
    struct node *t = head;
    while (t) {
        struct node *n = t;
        t = t->next;
        free(n);
    }
    head = tail = NULL;
    struct node2 *h = top;
    while (h) {
        struct node2 *n = h;
        h = h->next;
        free(n);
    }
    top = NULL;
    NetRevenue = 0;
}

/* Get parked list into an array (for UI) */
#define MAX_LIST 1024
static struct node *list_buf[MAX_LIST];
static int list_count = 0;
static void refresh_list_buf() {
    list_count = 0;
    struct node *t = head;
    while (t && list_count < MAX_LIST) {
        list_buf[list_count++] = t;
        t = t->next;
    }
}

/* Format time to string */
static void format_time(time_t ts, char *buf, size_t bufsz) {
    struct tm tm;
    localtime_r(&ts, &tm);
    strftime(buf, bufsz, "%Y-%m-%d %H:%M:%S", &tm);
}

/* --- Nuklear GUI state variables --- */

static int logged_in = 0;
static char login_buffer[64] = {0};
static int show_login_error = 0;

/* Park form fields */
static char park_vehicle_number[50] = {0};
static int park_vehicle_choice = 1; /* 1 Car, 2 Bike */
static char park_name[50] = {0};
static char park_mobile_str[30] = {0};
static int park_emergency = 0;
static int park_washing = 0;
static int park_repair = 0;
static int park_air = 0;
static char last_park_msg[128] = {0};
static int last_park_id = 0;

/* Remove form */
static char remove_id_str[16] = {0};
static char last_receipt[512] = {0};

/* History scroll index */
static int history_scroll = 0;

/* Misc UI flags */
static int show_confirm_reset = 0;
static int change_pass_open = 0;
static char old_pass_buf[50] = {0};
static char new_pass_buf[50] = {0};
static char change_pass_msg[128] = {0};

/* Seed rand once */
static void seed_rand() {
    static int seeded = 0;
    if (!seeded) { srand((unsigned)time(NULL)); seeded = 1; }
}

/* --- Main UI drawing --- */

static void draw_ui(struct nk_context *ctx, SDL_Window *win) {
    /* Main window */
    if (nk_begin(ctx, "MR Parking Services", nk_rect(20, 20, 980, 700),
                 NK_WINDOW_BORDER|NK_WINDOW_MOVABLE|NK_WINDOW_SCALABLE|
                 NK_WINDOW_MINIMIZABLE|NK_WINDOW_TITLE)) {

        nk_layout_row_dynamic(ctx, 25, 1);
        nk_label(ctx, "Welcome to MR Parking Services (Nuklear GUI)", NK_TEXT_LEFT);

        nk_layout_row_begin(ctx, NK_STATIC, 28, 2);
        nk_layout_row_push(ctx, 0.6f);
        nk_label(ctx, "Services & Costs: Bike 20/hr | Car 50/hr | Washing 100 | Repair 200 | Air free", NK_TEXT_LEFT);
        nk_layout_row_push(ctx, 0.4f);
        nk_label(ctx, logged_in ? "Status: Admin logged in" : "Status: Not logged in", NK_TEXT_RIGHT);
        nk_layout_row_end(ctx);

        nk_layout_row_dynamic(ctx, 10, 1);
        nk_separator(ctx);

        /* Left column: buttons */
        nk_layout_row_begin(ctx, NK_STATIC, 300, 2);
        nk_layout_row_push(ctx, 250);
        nk_group_begin(ctx, "Controls", NK_WINDOW_BORDER|NK_WINDOW_TITLE);
        nk_layout_row_dynamic(ctx, 28, 1);
        if (nk_button_label(ctx, "Park Vehicle")) {
            /* focus will be on Park panel automatically */
        }
        if (nk_button_label(ctx, "Remove Vehicle")) {}
        if (nk_button_label(ctx, "Show Parking Status")) {}
        if (nk_button_label(ctx, "Show Exit History")) {}
        if (nk_button_label(ctx, "Show Revenue")) {}
        if (nk_button_label(ctx, "Reset System")) {
            show_confirm_reset = 1;
        }
        if (nk_button_label(ctx, "Change Admin Password")) {
            change_pass_open = 1;
        }
        if (nk_button_label(ctx, "Logout")) {
            logged_in = 0; strncpy(login_buffer, "", sizeof(login_buffer));
        }
        nk_group_end(ctx);

        nk_layout_row_push(ctx, 720);
        /* Right: tabs */
        static int tab = 0;
        nk_layout_row_dynamic(ctx, 24, 1);
        if (nk_combo_begin_label(ctx, tab==0?"Park":tab==1?"Remove":tab==2?"Status":tab==3?"History":"Misc", nk_vec2(200,200))) {
            nk_layout_row_dynamic(ctx, 20, 1);
            if (nk_option_label(ctx, "Park", tab==0)) tab = 0;
            if (nk_option_label(ctx, "Remove", tab==1)) tab = 1;
            if (nk_option_label(ctx, "Status", tab==2)) tab = 2;
            if (nk_option_label(ctx, "History", tab==3)) tab = 3;
            nk_combo_end(ctx);
        }

        /* Tab content */
        if (tab == 0) {
            nk_group_begin(ctx, "ParkPanel", NK_WINDOW_BORDER);
            nk_layout_row_dynamic(ctx, 22, 2);
            nk_label(ctx, "Vehicle Number:", NK_TEXT_RIGHT);
            nk_edit_string_zero_terminated(ctx, NK_EDIT_SIMPLE, park_vehicle_number, sizeof(park_vehicle_number), nk_filter_default);
            nk_label(ctx, "Customer Name:", NK_TEXT_RIGHT);
            nk_edit_string_zero_terminated(ctx, NK_EDIT_SIMPLE, park_name, sizeof(park_name), nk_filter_default);
            nk_label(ctx, "Mobile Number:", NK_TEXT_RIGHT);
            nk_edit_string_zero_terminated(ctx, NK_EDIT_SIMPLE, park_mobile_str, sizeof(park_mobile_str), nk_filter_decimal);
            nk_label(ctx, "Vehicle Type:", NK_TEXT_RIGHT);
            nk_layout_row_dynamic(ctx, 22, 3);
            if (nk_option_label(ctx, "Car", park_vehicle_choice==1)) park_vehicle_choice = 1;
            if (nk_option_label(ctx, "Bike", park_vehicle_choice==2)) park_vehicle_choice = 2;
            nk_layout_row_dynamic(ctx, 22, 2);
            nk_checkbox_label(ctx, "Emergency", &park_emergency);
            nk_checkbox_label(ctx, "Washing", &park_washing);
            nk_checkbox_label(ctx, "Repair", &park_repair);
            nk_checkbox_label(ctx, "Air", &park_air);

            nk_layout_row_dynamic(ctx, 28, 2);
            if (nk_button_label(ctx, "Park Now")) {
                seed_rand();
                if (strlen(park_vehicle_number) < 2 || strlen(park_name) < 2) {
                    snprintf(last_park_msg, sizeof(last_park_msg), "Fill in vehicle number and name.");
                } else if (strlen(park_mobile_str) < 6) {
                    snprintf(last_park_msg, sizeof(last_park_msg), "Enter valid mobile.");
                } else {
                    long long mobile = atoll(park_mobile_str);
                    char vtype[20];
                    if (park_vehicle_choice == 1) strcpy(vtype, "Car");
                    else strcpy(vtype, "Bike");
                    int id = 0;
                    int ok = do_park(park_vehicle_number, vtype, park_name, mobile, park_emergency, park_washing, park_repair, park_air, &id);
                    if (!ok) {
                        snprintf(last_park_msg, sizeof(last_park_msg), "Failed to park: maybe full or duplicate number.");
                    } else {
                        last_park_id = id;
                        snprintf(last_park_msg, sizeof(last_park_msg), "Parked OK. Customer ID: %d", id);
                        /* clear form */
                        park_vehicle_number[0] = park_name[0] = park_mobile_str[0] = 0;
                        park_emergency = park_washing = park_repair = park_air = 0;
                        refresh_list_buf();
                    }
                }
            }
            nk_label(ctx, last_park_msg, NK_TEXT_LEFT);
            nk_group_end(ctx);
        } else if (tab == 1) {
            nk_group_begin(ctx, "RemovePanel", NK_WINDOW_BORDER);
            nk_layout_row_dynamic(ctx, 20, 2);
            nk_label(ctx, "Enter Customer ID to remove:", NK_TEXT_RIGHT);
            nk_edit_string_zero_terminated(ctx, NK_EDIT_SIMPLE, remove_id_str, sizeof(remove_id_str), nk_filter_decimal);
            nk_layout_row_dynamic(ctx, 28, 2);
            if (nk_button_label(ctx, "Remove")) {
                int id = atoi(remove_id_str);
                if (id <= 0) {
                    snprintf(last_receipt, sizeof(last_receipt), "Enter a valid numeric ID.");
                } else {
                    int total=0, hours=0;
                    char name[50]={0}, vehno[50]={0}, vtype[20]={0};
                    long long mobile=0;
                    int ok = do_remove(id, &total, name, &mobile, vehno, vtype, &hours);
                    if (!ok) {
                        snprintf(last_receipt, sizeof(last_receipt), "No vehicle found with ID %d", id);
                    } else {
                        char timestr[64];
                        snprintf(last_receipt, sizeof(last_receipt),
                                 "====== RECEIPT ======\nName: %s\nMobile: %lld\nVehicle: %s (%s)\nHours: %d\nTotal: Rs %d\n======================",
                                 name, mobile, vehno, vtype, hours, total);
                        refresh_list_buf();
                    }
                }
            }
            nk_spacing(ctx, 1);
            nk_label(ctx, last_receipt, NK_TEXT_LEFT);
            nk_group_end(ctx);
        } else if (tab == 2) {
            nk_group_begin(ctx, "StatusPanel", NK_WINDOW_BORDER);
            refresh_list_buf();
            nk_layout_row_dynamic(ctx, 20, 1);
            nk_label(ctx, "Current Parked Vehicles:", NK_TEXT_LEFT);
            nk_layout_row_dynamic(ctx, 220, 1);
            if (list_count == 0) {
                nk_label(ctx, "Parking is empty.", NK_TEXT_LEFT);
            } else {
                nk_layout_row_dynamic(ctx, 18, 1);
                for (int i=0;i<list_count;i++) {
                    struct node *n = list_buf[i];
                    char timestr[64];
                    format_time(n->entry, timestr, sizeof(timestr));
                    char buff[256];
                    snprintf(buff, sizeof(buff), "Slot %d | ID:%d | %s | %s | %s", i+1, n->customer_id, n->vehicle_number, n->Vehicle_type, timestr);
                    nk_label(ctx, buff, NK_TEXT_LEFT);
                }
            }
            nk_group_end(ctx);
        } else if (tab == 3) {
            nk_group_begin(ctx, "HistoryPanel", NK_WINDOW_BORDER);
            nk_layout_row_dynamic(ctx, 20, 2);
            nk_label(ctx, "Exit History (latest first):", NK_TEXT_LEFT);
            nk_label(ctx, "", NK_TEXT_RIGHT);
            nk_layout_row_dynamic(ctx, 260, 1);
            struct node2 *h = top;
            int rec = 0;
            if (!h) nk_label(ctx, "No history yet.", NK_TEXT_LEFT);
            while (h) {
                char buff[256];
                snprintf(buff, sizeof(buff), "Record %d | %s | %s | %d hrs | Rs %d", ++rec, h->number, h->type, h->duration, h->amount);
                nk_label(ctx, buff, NK_TEXT_LEFT);
                h = h->next;
            }
            nk_group_end(ctx);
        }
        nk_layout_row_dynamic(ctx, 10, 1);
        nk_separator(ctx);
        nk_layout_row_dynamic(ctx, 22, 2);
        /* bottom row: revenue and capacity info */
        char info[256];
        snprintf(info, sizeof(info), "Capacity: %d | Occupied: %d | Total Revenue: Rs %d", capacity, count_parked(), NetRevenue);
        nk_label(ctx, info, NK_TEXT_LEFT);
        nk_layout_row_dynamic(ctx, 10, 1);
        nk_separator(ctx);
        /* Reset confirmation modal */
        if (show_confirm_reset) {
            if (nk_popup_begin(ctx, NK_POPUP_STATIC, "Confirm Reset", NK_WINDOW_CLOSABLE, nk_rect(300,200,380,140))) {
                nk_layout_row_dynamic(ctx, 20, 1);
                nk_label(ctx, "Are you sure you want to RESET the system? This clears all data.", NK_TEXT_LEFT);
                nk_layout_row_dynamic(ctx, 28, 2);
                if (nk_button_label(ctx, "Yes - Reset")) {
                    do_reset();
                    show_confirm_reset = 0;
                }
                if (nk_button_label(ctx, "Cancel")) {
                    show_confirm_reset = 0;
                }
                nk_popup_end(ctx);
            } else {
                show_confirm_reset = 0;
            }
        }
        /* Change password dialog */
        if (change_pass_open) {
            if (nk_popup_begin(ctx, NK_POPUP_STATIC, "Change Admin Password", NK_WINDOW_CLOSABLE, nk_rect(320,220,400,180))) {
                nk_layout_row_dynamic(ctx, 20, 1);
                nk_label(ctx, "Enter old password and new password:", NK_TEXT_LEFT);
                nk_layout_row_dynamic(ctx, 22, 1);
                nk_edit_string_zero_terminated(ctx, NK_EDIT_SIMPLE, old_pass_buf, sizeof(old_pass_buf), nk_filter_default);
                nk_edit_string_zero_terminated(ctx, NK_EDIT_SIMPLE, new_pass_buf, sizeof(new_pass_buf), nk_filter_default);
                nk_layout_row_dynamic(ctx, 28, 2);
                if (nk_button_label(ctx, "Change")) {
                    if (strcmp(old_pass_buf, password) == 0) {
                        strncpy(password, new_pass_buf, sizeof(password)-1);
                        snprintf(change_pass_msg, sizeof(change_pass_msg), "Password changed.");
                        change_pass_open = 0;
                        old_pass_buf[0] = new_pass_buf[0] = 0;
                    } else {
                        snprintf(change_pass_msg, sizeof(change_pass_msg), "Old password incorrect.");
                    }
                }
                if (nk_button_label(ctx, "Cancel")) {
                    change_pass_open = 0;
                    old_pass_buf[0] = new_pass_buf[0] = 0;
                }
                nk_label(ctx, change_pass_msg, NK_TEXT_LEFT);
                nk_popup_end(ctx);
            } else {
                change_pass_open = 0;
            }
        }

        nk_layout_row_dynamic(ctx, 18, 1);
        nk_label(ctx, "Tip: Use Park for quick entry. Remove by Customer ID shown on parking list.", NK_TEXT_LEFT);

        nk_layout_row_dynamic(ctx, 10, 1);
    }
    nk_end(ctx);
}

/* --- Login window --- */
static void draw_login(struct nk_context *ctx) {
    if (nk_begin(ctx, "Login", nk_rect(360, 120, 320, 200),
                 NK_WINDOW_BORDER|NK_WINDOW_TITLE|NK_WINDOW_NO_SCROLLBAR)) {
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label(ctx, "Admin Login", NK_TEXT_CENTERED);
        nk_layout_row_dynamic(ctx, 18, 1);
        nk_label(ctx, "Password:", NK_TEXT_LEFT);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_PASSWORD, login_buffer, sizeof(login_buffer), nk_filter_default);
        nk_layout_row_dynamic(ctx, 28, 2);
        if (nk_button_label(ctx, "Login")) {
            if (admin_auth(login_buffer)) {
                logged_in = 1;
                show_login_error = 0;
            } else {
                show_login_error = 1;
            }
            login_buffer[0] = 0;
        }
        if (show_login_error) {
            nk_layout_row_dynamic(ctx, 18, 1);
            nk_label(ctx, "Incorrect password. Try again.", NK_TEXT_LEFT);
        }
    }
    nk_end(ctx);
}

/* --- Main: SDL + Nuklear loop --- */
int main(void) {
    seed_rand();

    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER|SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    /* Create window and GL context */
    SDL_Window *win = SDL_CreateWindow("MR Parking Services - Nuklear GUI",
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       1024, 768, SDL_WINDOW_OPENGL|SDL_WINDOW_SHOWN|SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GLContext glContext = SDL_GL_CreateContext(win);
    if (!glContext) {
        fprintf(stderr, "SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetSwapInterval(1); /* vsync */

    /* Nuklear setup */
    struct nk_context *ctx = nk_sdl_init(win);
    struct nk_font_atlas *atlas;
    nk_sdl_font_stash_begin(&atlas);
    nk_sdl_font_stash_end();

    /* Main loop */
    int running = 1;
    while (running) {
        SDL_Event e;
        nk_input_begin(ctx);
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            nk_sdl_handle_event(&e);
        }
        nk_input_end(ctx);

        /* clear background */
        glViewport(0, 0, 1024, 768);
        glClear(GL_COLOR_BUFFER_BIT);
        glClearColor(0.1f, 0.12f, 0.14f, 1.0f);

        if (!logged_in) {
            draw_login(ctx);
        } else {
            draw_ui(ctx, win);
        }

        /* Render */
        nk_sdl_render(NK_ANTI_ALIASING_ON);
        SDL_GL_SwapWindow(win);
        SDL_Delay(16); /* ~60 FPS */
    }

    /* Cleanup */
    nk_sdl_shutdown();
    SDL_GL_DeleteContext(glContext);
    SDL_DestroyWindow(win);
    SDL_Quit();

    do_reset(); /* free memory */
    return 0;
}
