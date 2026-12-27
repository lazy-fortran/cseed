int get_byte();
void put_byte(int byte);
void put_error_byte(int byte);
/* The result of main is the status */
int main() { put_error_byte('2'); return 2; }
