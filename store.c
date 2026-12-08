#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "store.h"

static void strip_newline(char *str) {
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r')) {
        str[--len] = '\0';
    }
}

void store_init(Store *s) {
    memset(s, 0, sizeof(Store));
    s->next_batch_id = 1;
}

void store_free(Store *s) {
    Product *p = s->products;
    while (p != NULL) {
        Product *next_p = p->next;
        Batch *b = p->head;
        while (b != NULL) {
            Batch *next_b = b->next;
            free(b);
            b = next_b;
        }
        free(p);
        p = next_p;
    }
    s->products = NULL;
}

Product *find_product(Store *s, const char *pid) {
    Product *p = s->products;
    while (p != NULL) {
        int cmp = strcmp(p->pid, pid);
        if (cmp == 0) {
            return p;
        }
        if (cmp > 0) {
            return NULL;
        }
        p = p->next;
    }
    return NULL;
}

Product *get_or_create_product(Store *s, const char *pid, const char *name) {
    Product *prev = NULL;
    Product *curr = s->products;
    while (curr != NULL && strcmp(curr->pid, pid) < 0) {
        prev = curr;
        curr = curr->next;
    }
    if (curr != NULL && strcmp(curr->pid, pid) == 0) {
        return curr;
    }

    Product *node = (Product *)malloc(sizeof(Product));
    if (node == NULL) {
        exit(1);
    }
    strcpy(node->pid, pid);
    strcpy(node->name, name);
    node->price = -1;
    node->head = NULL;
    node->tail = NULL;
    node->next = curr;

    if (prev == NULL) {
        s->products = node;
    } else {
        prev->next = node;
    }
    return node;
}

void add_batch(Product *p, int batch_id, int qty, int unit_cost) {
    Batch *b = (Batch *)malloc(sizeof(Batch));
    if (b == NULL) {
        exit(1);
    }
    b->id = batch_id;
    b->qty = qty;
    b->unit_cost = unit_cost;
    b->next = NULL;

    if (p->tail == NULL) {
        p->head = b;
    } else {
        p->tail->next = b;
    }
    p->tail = b;
}

void cmd_import(Store *s, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;
    }

    char line[256];
    int count = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_newline(line);
        char *p1 = strstr(line, "###");
        if (p1 == NULL) {
            continue;
        }
        char *p2 = strstr(p1 + 3, "@@@");
        if (p2 == NULL) {
            continue;
        }
        char *p3 = strstr(p2 + 3, "&&&");
        if (p3 == NULL) {
            continue;
        }

        char pid[MAX_ID_LEN];
        char name[MAX_NAME_LEN];
        size_t pid_len = (size_t)(p1 - line);
        size_t name_len = (size_t)(p2 - (p1 + 3));

        memcpy(pid, line, pid_len);
        pid[pid_len] = '\0';
        memcpy(name, p1 + 3, name_len);
        name[name_len] = '\0';

        int qty = atoi(p2 + 3);
        int cost = atoi(p3 + 3);

        Product *prod = get_or_create_product(s, pid, name);
        add_batch(prod, s->next_batch_id++, qty, cost);
        count++;
    }

    fclose(fp);
    printf("OK IMPORT %d\n", count);
}

void cmd_price(Store *s, const char *pid, int price) {
    Product *p = find_product(s, pid);
    if (p == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }
    p->price = price;
    printf("OK PRICE %s %d\n", pid, price);
}

void cmd_query(Store *s, const char *pid) {
    Product *p = find_product(s, pid);
    if (p == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }

    int total_stock = 0;
    for (Batch *b = p->head; b != NULL; b = b->next) {
        total_stock += b->qty;
    }

    if (p->price == -1) {
        printf("QUERY %s %s price=none stock=%d\n", p->pid, p->name, total_stock);
    } else {
        printf("QUERY %s %s price=%d stock=%d\n", p->pid, p->name, p->price, total_stock);
    }

    for (Batch *b = p->head; b != NULL; b = b->next) {
        printf("  #%d qty=%d cost=%d\n", b->id, b->qty, b->unit_cost);
    }
}

void cmd_report(Store *s) {
    printf("REPORT\n");
    for (Product *p = s->products; p != NULL; p = p->next) {
        int stock = 0;
        int value = 0;
        for (Batch *b = p->head; b != NULL; b = b->next) {
            stock += b->qty;
            value += b->qty * b->unit_cost;
        }
        if (stock > 0) {
            printf("  %s stock=%d value=%d\n", p->pid, stock, value);
        }
    }
    int profit = s->revenue - s->cogs - s->gift_cost;
    printf("REVENUE %d\n", s->revenue);
    printf("COGS %d\n", s->cogs);
    printf("GIFTCOST %d\n", s->gift_cost);
    printf("PROFIT %d\n", profit);
}

static Cart *find_cart(Store *s, const char *cid) {
    for (int i = 0; i < MAX_CARTS; i++) {
        if (s->carts[i].active && strcmp(s->carts[i].cid, cid) == 0) {
            return &s->carts[i];
        }
    }
    return NULL;
}

static int get_product_stock(const Product *p) {
    int total = 0;
    for (const Batch *b = p->head; b != NULL; b = b->next) {
        total += b->qty;
    }
    return total;
}

static int take_stock_fifo(Product *p, int qty) {
    int cost = 0;
    while (qty > 0 && p->head != NULL) {
        Batch *b = p->head;
        int take = (qty < b->qty) ? qty : b->qty;
        cost += take * b->unit_cost;
        b->qty -= take;
        qty -= take;
        if (b->qty == 0) {
            p->head = b->next;
            if (p->head == NULL) {
                p->tail = NULL;
            }
            free(b);
        }
    }
    return cost;
}

void cmd_cart(Store *s, const char *cid) {
    for (int i = 0; i < MAX_CARTS; i++) {
        if (!s->carts[i].active) {
            s->carts[i].active = 1;
            strcpy(s->carts[i].cid, cid);
            s->carts[i].item_count = 0;
            printf("OK CART %s\n", cid);
            return;
        }
    }
}

void cmd_add(Store *s, const char *cid, const char *pid, int qty) {
    Cart *c = find_cart(s, cid);
    if (c == NULL) {
        printf("ERR NO_CART\n");
        return;
    }
    if (find_product(s, pid) == NULL) {
        printf("ERR NO_PRODUCT\n");
        return;
    }

    for (int i = 0; i < c->item_count; i++) {
        if (strcmp(c->items[i].pid, pid) == 0) {
            c->items[i].qty += qty;
            printf("OK ADD %s %s %d\n", cid, pid, c->items[i].qty);
            return;
        }
    }

    strcpy(c->items[c->item_count].pid, pid);
    c->items[c->item_count].qty = qty;
    c->item_count++;
    printf("OK ADD %s %s %d\n", cid, pid, qty);
}
static Product *find_best_gift(Store *s) {
    Product *best = NULL;
    int best_diff = 0;
    for (Product *p = s->products; p != NULL; p = p->next) {
        if (p->price != -1 && p->head != NULL) {
            int diff = p->price - p->head->unit_cost;
            if (best == NULL || diff < best_diff) {
                best = p;
                best_diff = diff;
            }
        }
    }
    return best;
}
void cmd_checkout(Store *s, const char *cid) {
    Cart *c = find_cart(s, cid);
    if (c == NULL) {
        printf("ERR NO_CART\n");
        return;
    }

    c->active = 0;

    for (int i = 0; i < c->item_count - 1; i++) {
        for (int j = i + 1; j < c->item_count; j++) {
            if (strcmp(c->items[i].pid, c->items[j].pid) > 0) {
                CartItem tmp = c->items[i];
                c->items[i] = c->items[j];
                c->items[j] = tmp;
            }
        }
    }

    for (int i = 0; i < c->item_count; i++) {
        Product *p = find_product(s, c->items[i].pid);
        if (p->price == -1) {
            printf("ERR NO_PRICE\n");
            return;
        }
        if (get_product_stock(p) < c->items[i].qty) {
            printf("ERR INSUFFICIENT %s\n", p->pid);
            return;
        }
    }

    int promo_triggered = 0;
    if (s->promo.active) {
        for (int i = 0; i < c->item_count; i++) {
            if (strcmp(c->items[i].pid, s->promo.prod_a) == 0 && c->items[i].qty >= s->promo.min_qty) {
                promo_triggered = 1;
                break;
            }
        }
    }

    int total = 0;
    int cost = 0;
    int gift_cost = 0;

    printf("RECEIPT %s\n", c->cid);
    for (int i = 0; i < c->item_count; i++) {
        Product *p = find_product(s, c->items[i].pid);
        int qty = c->items[i].qty;
        int is_discounted = (promo_triggered && strcmp(p->pid, s->promo.prod_b) == 0);
        int percent = is_discounted ? s->promo.percent : 100;
        int subtotal = (p->price * qty * percent + 50) / 100;

        total += subtotal;
        cost += take_stock_fifo(p, qty);

        if (is_discounted) {
            printf("  %s x%d @%d *%d%% = %d\n", p->pid, qty, p->price, percent, subtotal);
        } else {
            printf("  %s x%d @%d = %d\n", p->pid, qty, p->price, subtotal);
        }
    }

    printf("TOTAL %d\n", total);
    printf("COST %d\n", cost);

    int gifts_earned = total / 1000;
    int gifts_given = 0;
    for (int i = 0; i < gifts_earned; i++) {
        Product *gift = find_best_gift(s);
        if (gift == NULL) {
            break;
        }
        int g_cost = take_stock_fifo(gift, 1);
        gift_cost += g_cost;
        gifts_given++;
        printf("GIFT %s @%d\n", gift->pid, g_cost);
    }

    if (gifts_given == 0) {
        printf("GIFT none\n");
    }
    if (gifts_given < gifts_earned) {
        printf("GIFT_SHORT %d\n", gifts_earned - gifts_given);
    }

    int profit = total - cost - gift_cost;
    s->revenue += total;
    s->cogs += cost;
    s->gift_cost += gift_cost;

    printf("PROFIT %d\n", profit);
}
void cmd_promo(Store *s, const char *prod_a, int min_qty, const char *prod_b, int percent) {
    s->promo.active = 1;
    strcpy(s->promo.prod_a, prod_a);
    s->promo.min_qty = min_qty;
    strcpy(s->promo.prod_b, prod_b);
    s->promo.percent = percent;
    printf("OK PROMO\n");
}
void cmd_save(Store *s, const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;
    }

    int prod_count = 0;
    int batch_count = 0;
    for (Product *p = s->products; p != NULL; p = p->next) {
        prod_count++;
        for (Batch *b = p->head; b != NULL; b = b->next) {
            batch_count++;
        }
    }

    fprintf(fp, "NEXT_BATCH %d\n", s->next_batch_id);

    fprintf(fp, "PRODUCTS %d\n", prod_count);
    for (Product *p = s->products; p != NULL; p = p->next) {
        fprintf(fp, "%s %d\n%s\n", p->pid, p->price, p->name);
    }

    if (s->promo.active) {
        fprintf(fp, "PROMO 1\n");
        fprintf(fp, "%s %d %s %d\n", s->promo.prod_a, s->promo.min_qty, s->promo.prod_b, s->promo.percent);
    } else {
        fprintf(fp, "PROMO 0\n");
    }

    fprintf(fp, "TOTALS %d %d %d\n", s->revenue, s->cogs, s->gift_cost);

    fprintf(fp, "BATCHES %d\n", batch_count);
    for (Product *p = s->products; p != NULL; p = p->next) {
        for (Batch *b = p->head; b != NULL; b = b->next) {
            fprintf(fp, "%s %d %d %d\n", p->pid, b->id, b->qty, b->unit_cost);
        }
    }

    fclose(fp);
    printf("OK SAVE\n");
}

void cmd_load(Store *s, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("ERR FILE_OPEN\n");
        return;
    }

    store_free(s);
    store_init(s);

    char line[256];

    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "NEXT_BATCH %d", &s->next_batch_id);
    }

    int prod_count = 0;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "PRODUCTS %d", &prod_count);
    }
    for (int i = 0; i < prod_count; i++) {
        char pid[MAX_ID_LEN];
        int price = -1;
        if (fgets(line, sizeof(line), fp) != NULL) {
            sscanf(line, "%15s %d", pid, &price);
        }
        if (fgets(line, sizeof(line), fp) != NULL) {
            strip_newline(line);
            Product *p = get_or_create_product(s, pid, line);
            p->price = price;
        }
    }

    int promo_count = 0;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "PROMO %d", &promo_count);
    }
    if (promo_count == 1 && fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "%15s %d %15s %d", s->promo.prod_a, &s->promo.min_qty, s->promo.prod_b, &s->promo.percent);
        s->promo.active = 1;
    }

    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "TOTALS %d %d %d", &s->revenue, &s->cogs, &s->gift_cost);
    }

    int batch_count = 0;
    if (fgets(line, sizeof(line), fp) != NULL) {
        sscanf(line, "BATCHES %d", &batch_count);
    }
    for (int i = 0; i < batch_count; i++) {
        char pid[MAX_ID_LEN];
        int bid, qty, cost;
        if (fgets(line, sizeof(line), fp) != NULL) {
            if (sscanf(line, "%15s %d %d %d", pid, &bid, &qty, &cost) == 4) {
                Product *p = find_product(s, pid);
                if (p != NULL) {
                    add_batch(p, bid, qty, cost);
                }
            }
        }
    }

    fclose(fp);
    printf("OK LOAD\n");
}