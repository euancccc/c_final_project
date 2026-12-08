#ifndef STORE_H
#define STORE_H

#define MAX_ID_LEN    16
#define MAX_NAME_LEN  32
#define MAX_PRODUCTS  100
#define MAX_CARTS     10

typedef struct Batch {
    int id;
    int qty;
    int unit_cost;
    struct Batch *next;
} Batch;

typedef struct Product {
    char pid[MAX_ID_LEN];
    char name[MAX_NAME_LEN];
    int price;
    Batch *head;
    Batch *tail;
    struct Product *next;
} Product;

typedef struct CartItem {
    char pid[MAX_ID_LEN];
    int qty;
} CartItem;

typedef struct Cart {
    int active;
    char cid[MAX_ID_LEN];
    CartItem items[MAX_PRODUCTS];
    int item_count;
} Cart;

typedef struct Promo {
    int active;
    char prod_a[MAX_ID_LEN];
    int min_qty;
    char prod_b[MAX_ID_LEN];
    int percent;
} Promo;

typedef struct Store {
    Product *products;
    int next_batch_id;
    Promo promo;
    int revenue;
    int cogs;
    int gift_cost;
    Cart carts[MAX_CARTS];
} Store;

void store_init(Store *s);
void store_free(Store *s);
Product *find_product(Store *s, const char *pid);
Product *get_or_create_product(Store *s, const char *pid, const char *name);
void add_batch(Product *p, int batch_id, int qty, int unit_cost);
void cmd_import(Store *s, const char *filename);
void cmd_price(Store *s, const char *pid, int price);
void cmd_query(Store *s, const char *pid);
void cmd_report(Store *s);
void cmd_cart(Store *s, const char *cid);
void cmd_add(Store *s, const char *cid, const char *pid, int qty);
void cmd_checkout(Store *s, const char *cid);
void cmd_promo(Store *s, const char *prod_a, int min_qty, const char *prod_b, int percent);
void cmd_save(Store *s, const char *filename);
void cmd_load(Store *s, const char *filename);

#endif