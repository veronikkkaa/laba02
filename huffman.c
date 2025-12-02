#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Node {                       //node это типа нам узел для дерева пон?
    unsigned char symbol;
    unsigned int freq;
    struct Node *left;
    struct Node *right;
} Node;



//новый узел иии возвращает указатель но новый узел
Node* create_node(unsigned char symbol, unsigned int freq) {
    Node* node = (Node*)malloc(sizeof(Node));
    if (node == NULL) {
        perror("ERROR: memory");
        exit(EXIT_FAILURE);
    }
    node->symbol = symbol;
    node->freq = freq;
    node->left = NULL;
    node->right = NULL;
    return node;
}


//функция чтобы файлик читать
void  build_frequency_table(const char* filename, unsigned int freq[]) {
    FILE* file = fopen(filename, "rb");   
    if(!file) {
        perror("Error:the file is tired");
        exit(EXIT_FAILURE);
    }

     for (int i = 0; i < 256; i++) {
        freq[i] = 0;
     }

    int byte = 0;

    while((byte = fgetc(file)) != EOF) {
        freq[(unsigned char)byte]++;
        }
    fclose(file);    
}


//функция для сравнения элементов
int compare_nodes(const void* a, const void* b) {          
    Node* na = *(Node**)a;
    Node* nb = *(Node**)b;
    return (na->freq > nb->freq) - (na->freq < nb->freq);
}


//дерево сажаааааем
Node* build_huffman_tree(unsigned int freq[]) {
    Node* nodes[256];
    int count = 0;
    //листики
    for (int i = 0; i < 256; i++) {
        if (freq[i] > 0) { 
            nodes[count++] = create_node((unsigned char)i, freq[i]);
        }
    }

    if(count == 0) {
        return NULL;
    }

    if(count == 1) {
        Node* dummy = create_node(0, 0);
        Node* root = create_node(0, freq[nodes[0]->symbol]);
        root->left = nodes[0];
        root->right = dummy;
        return root;
    }
    
    while (count > 1) {
        qsort(nodes, count, sizeof(Node*), compare_nodes);

        Node* left = nodes[0];
        Node* right = nodes[1];

        Node* parent = create_node(0, left->freq + right->freq);
        parent->left = left;
        parent->right = right;

        nodes[0] = parent;
        for(int i = 1; i < count - 1; i++) {
            nodes[i] = nodes[i + 1];
        }
        count--;
    }
    return nodes[0];  }

void generate_codes_recursive(Node* root, char* code, int depth, char* codes[]) {
    if (root == NULL) return;

    if (root->left == NULL && root->right == NULL) {
        code[depth] = '\0';
        codes[root->symbol] = strdup(code);
        return;
    }

    code[depth] = '0';
    generate_codes_recursive(root->left, code, depth + 1, codes);

    code[depth] = '1';
    generate_codes_recursive(root->right, code, depth + 1, codes);
}

void generate_codes(Node* root, char* codes[]) {
    char code[256];
    generate_codes_recursive(root, code, 0, codes);
}

void write_bit(FILE* out, int bit, unsigned char* buffer, int* bits_count) {
    *buffer = (*buffer << 1) | (bit & 1);
    (*bits_count)++;

    if (*bits_count == 8) {
        fwrite(buffer, 1, 1, out);
        *buffer = 0;
        *bits_count = 0;
    }
}


//памяяять без утечек чтоб с кайфом
void free_tree(Node* root) {
    if (root == NULL) return;
    free_tree(root->left);
    free_tree(root->right);
    free(root);
}

void decode_file(const char* input_file, const char* output_file) {
    FILE* in = fopen(input_file, "rb");
    FILE* out = fopen(output_file, "wb");
    if (!in || !out) {
        perror("Error: failed to open files");
        exit(EXIT_FAILURE);
    }

    unsigned int freq[256];
    if (fread(freq, sizeof(unsigned int), 256, in) != 256) {
        fprintf(stderr, "Error: could not read frequency table\n");
        exit(EXIT_FAILURE);
    }

    unsigned long long total_bits;
    if (fread(&total_bits, sizeof(unsigned long long), 1, in) != 1) {
        fprintf(stderr, "Error: could not read bit count\n");
        exit(EXIT_FAILURE);
    }

    Node* root = build_huffman_tree(freq);
    if (!root) {
        fprintf(stderr, "Error: empty Huffman tree\n");
        exit(EXIT_FAILURE);
    }

    Node* current = root;
    unsigned char byte_buffer;
    unsigned long long bits_read = 0;
    while (bits_read < total_bits && fread(&byte_buffer, 1, 1, in) == 1) {
        for (int i = 0; i < 8 && bits_read < total_bits; i++) {
            int bit = (byte_buffer >> (7 - i)) & 1;
            bits_read++;

            if (bit == 0) {
                current = current->left;
            } else {
                current = current->right;
            }

            if (current->left == NULL && current->right == NULL) {
                fputc(current->symbol, out);
                current = root;
            }
        }
    }
    fclose(in);
    fclose(out);
}

void encode_file(const char* input_file, const char* output_file, unsigned int freq[], char* codes[]) {
    FILE* in = fopen(input_file, "rb");
    FILE* out = fopen(output_file, "wb");
    if (!in || !out) {
        perror("Error: failed to open files");
        exit(EXIT_FAILURE);
    }

    // 1. Записываем таблицу частот (256 unsigned int)
    fwrite(freq, sizeof(unsigned int), 256, out);

    // 2. Записываем заглушку для total_bits (8 байт)
    unsigned long long total_bits = 0;
    fwrite(&total_bits, sizeof(unsigned long long), 1, out);

    // 3. Побитовое кодирование
    unsigned char bit_buffer = 0;
    int bits_in_buffer = 0;
    int byte;

    while ((byte = fgetc(in)) != EOF) {
        unsigned char symbol = (unsigned char)byte;
        char* code = codes[symbol];
        if (!code) continue;

        for (int i = 0; code[i] != '\0'; i++) {
            int bit = (code[i] == '1') ? 1 : 0;
            write_bit(out, bit, &bit_buffer, &bits_in_buffer);
            total_bits++;
        }
    }

    // 4. Дозаписываем остаток буфера
    if (bits_in_buffer > 0) {
        bit_buffer <<= (8 - bits_in_buffer);
        fwrite(&bit_buffer, 1, 1, out);
    }

    fclose(in);
    fclose(out);

    // 5. Перезаписываем total_bits по известному смещению
    out = fopen(output_file, "r+b");
    if (!out) {
        perror("Error: cannot reopen output file for updating total_bits");
        exit(EXIT_FAILURE);
    }

    // Смещение = 256 * sizeof(unsigned int)
    fseek(out, 256 * sizeof(unsigned int), SEEK_SET);
    fwrite(&total_bits, sizeof(unsigned long long), 1, out);
    fclose(out);

    // 6. Вывод статистики
    FILE* check_in = fopen(input_file, "rb");
    FILE* check_out = fopen(output_file, "rb");
    fseek(check_in, 0, SEEK_END);
    fseek(check_out, 0, SEEK_END);
    long size_in = ftell(check_in);
    long size_out = ftell(check_out);
    fclose(check_in);
    fclose(check_out);

    double compression_ratio = (size_out > 0) ? (double)size_in / size_out : 0.0;
    printf("Original size: %ld bytes\n", size_in);
    printf("Compressed size: %ld bytes\n", size_out);
    printf("Compression ratio: %.2f\n", compression_ratio);
}

int main(int argc, char* argv[]) {
    if (argc != 4) {
        fprintf(stderr, "Usage: %s encode|decode <input_file> <output_file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    char* mode = argv[1];
    char* input_file = argv[2];
    char* output_file = argv[3];

    if (strcmp(mode, "encode") == 0) {
        unsigned int freq[256];
        build_frequency_table(input_file, freq);

        Node* root = build_huffman_tree(freq);
        if (!root) {
            fprintf(stderr, "Error: cannot build Huffman tree\n");
            return EXIT_FAILURE;
        }

        char* codes[256] = {0};
        generate_codes(root, codes);

        encode_file(input_file, output_file, freq, codes);

    } else if (strcmp(mode, "decode") == 0) {
        decode_file(input_file, output_file);

    } else {
        fprintf(stderr, "Error: mode must be 'encode' or 'decode'\n");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}