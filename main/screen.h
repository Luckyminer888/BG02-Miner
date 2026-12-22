#ifndef SCREEN_H_
#define SCREEN_H_

esp_err_t screen_start(void * pvParameters);
void screen_next(void);
void update_price_label(const char *new_price,  const char *percent_change);

#endif /* SCREEN_H_ */
