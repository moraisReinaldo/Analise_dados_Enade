#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mpi.h>

#define MAX_LINE_LENGTH 1024
#define TARGET_CO_GRUPO 72 // Tecnologia em Análise e Desenvolvimento de Sistemas

// Structure to hold student data for filtering
typedef struct {
    int co_curso;
    int co_grupo;
} StudentInfo;

// Function to parse a line from arq1 and extract CO_CURSO and CO_GRUPO
// Returns 1 if successful, 0 otherwise
int parse_arq1_line(char* line, int* co_curso, int* co_grupo) {
    char* token;
    char* rest = line;

    // Skip NU_ANO
    strsep(&rest, ";");
    if (rest == NULL) return 0;

    // Get CO_CURSO
    token = strsep(&rest, ";");
    if (token == NULL) return 0;
    *co_curso = atoi(token);

    // Skip PESO_AMOSTRA, TP_INSCRICAO, CO_IES, CO_CATEGAD, CO_ORGACAD
    for (int i = 0; i < 5; i++) {
        strsep(&rest, ";"); 
        if (rest == NULL) return 0; 
    }

    // Get CO_GRUPO
    token = strsep(&rest, ";");
    if (token == NULL) return 0;
    *co_grupo = atoi(token);

    return 1;
}

// Function to parse a line from arq5 and extract TP_SEXO and TP_INSCRICAO
// Returns 1 if successful, 0 otherwise
int parse_arq5_line(char* line, int* co_curso, char* tp_sexo, int* tp_inscricao) {
    char* token;
    char* rest = line;

    // Skip NU_ANO
    strsep(&rest, ";"); 
    if (rest == NULL) return 0;

    // Get CO_CURSO
    token = strsep(&rest, ";");
    if (token == NULL) return 0;
    *co_curso = atoi(token);

    // Skip PESO_AMOSTRA
    strsep(&rest, ";");
    if (rest == NULL) return 0;

    // Get TP_INSCRICAO
    token = strsep(&rest, ";");
    if (token == NULL) return 0;
    *tp_inscricao = atoi(token); 

    // Get TP_SEXO
    token = strsep(&rest, ";");
    if (token == NULL) return 0;

    // Extract the character for TP_SEXO, handling quotes
    if (strlen(token) >= 3 && token[0] == '"' && token[2] == '"') {
        *tp_sexo = token[1];
    } else if (strlen(token) >= 1) {
        *tp_sexo = token[0];
    } else {
        return 0; // Invalid TP_SEXO format
    }

    return 1;
}

// Function to parse a line from arqX and extract CO_CURSO and a single char question (QE_I18, QE_I12, QE_I21, QE_I28)
// Returns 1 if successful, 0 otherwise
int parse_arq_question_line(char* line, int* co_curso, char* question_value) {
    char* token;
    char* rest = line;

    // Skip NU_ANO
    strsep(&rest, ";");
    if (rest == NULL) return 0;

    // Get CO_CURSO
    token = strsep(&rest, ";");
    if (token == NULL) return 0;
    *co_curso = atoi(token);

    // Skip PESO_AMOSTRA, TP_INSCRICAO
    for (int i = 0; i < 2; i++) {
        strsep(&rest, ";"); 
        if (rest == NULL) return 0; 
    }

    // Get question_value
    token = strsep(&rest, ";");
    if (token == NULL) return 0;

    // Extract the character for question_value, handling quotes
    if (strlen(token) >= 3 && token[0] == '"' && token[2] == '"') {
        *question_value = token[1];
    } else if (strlen(token) >= 1) {
        *question_value = token[0];
    } else {
        return 0; // Invalid format
    }

    return 1;
}

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);

    int world_size;
    MPI_Comm_size(MPI_COMM_WORLD, &world_size);

    int world_rank;
    MPI_Comm_rank(MPI_COMM_WORLD, &world_rank);

    if (world_rank == 0) {
        printf("Iniciando o processamento dos microdados do ENADE 2008.\n");
    }

    // Path to the data directory
    const char* data_dir = "./data/"; // Adjusted for local execution

    // --- Step 1: Read arq1 to get CO_CURSO for TARGET_CO_GRUPO ---
    char filepath_arq1[256];
    snprintf(filepath_arq1, sizeof(filepath_arq1), "%smicrodados2008_arq1.txt", data_dir);

    FILE* file_arq1 = fopen(filepath_arq1, "r");
    if (file_arq1 == NULL) {
        fprintf(stderr, "Rank %d: Erro ao abrir o arquivo: %s\n", world_rank, filepath_arq1);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    char line_arq1[MAX_LINE_LENGTH];
    long long line_num_arq1 = 0;

    // Skip header line
    if (fgets(line_arq1, sizeof(line_arq1), file_arq1) == NULL) {
        fprintf(stderr, "Rank %d: Erro ao ler o cabeçalho do arquivo: %s\n", world_rank, filepath_arq1);
        fclose(file_arq1);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    // Temporary storage for CO_CURSO that belong to TARGET_CO_GRUPO
    int* relevant_co_cursos = NULL;
    int relevant_co_cursos_count = 0;
    int max_relevant_co_cursos = 100000; // Increased capacity
    relevant_co_cursos = (int*)malloc(max_relevant_co_cursos * sizeof(int));
    if (relevant_co_cursos == NULL) {
        fprintf(stderr, "Rank %d: Erro de alocação de memória para relevant_co_cursos.\n", world_rank);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    while (fgets(line_arq1, sizeof(line_arq1), file_arq1) != NULL) {
        line_arq1[strcspn(line_arq1, "\n")] = 0;
        char line_copy[MAX_LINE_LENGTH];
        strncpy(line_copy, line_arq1, sizeof(line_copy) - 1);
        line_copy[sizeof(line_copy) - 1] = '\0';

        int co_curso;
        int co_grupo;
        if (parse_arq1_line(line_copy, &co_curso, &co_grupo)) {
            if (co_grupo == TARGET_CO_GRUPO) {
                if (relevant_co_cursos_count < max_relevant_co_cursos) {
                    relevant_co_cursos[relevant_co_cursos_count++] = co_curso;
                } else {
                    fprintf(stderr, "Rank %d: Aviso: Capacidade de relevant_co_cursos excedida. Considere aumentar max_relevant_co_cursos.\n", world_rank);
                }
            }
        }
    }
    fclose(file_arq1);

    // --- Question 1: Quantos alunos se matricularam no curso? ---
    // Re-read arq1 to count lines for TARGET_CO_GRUPO.
    file_arq1 = fopen(filepath_arq1, "r"); // Reopen file
    if (file_arq1 == NULL) {
        fprintf(stderr, "Rank %d: Erro ao reabrir o arquivo: %s\n", world_rank, filepath_arq1);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }
    fgets(line_arq1, sizeof(line_arq1), file_arq1); // Skip header

    long long local_total_matriculated_students = 0;
    line_num_arq1 = 0;

    while (fgets(line_arq1, sizeof(line_arq1), file_arq1) != NULL) {
        line_arq1[strcspn(line_arq1, "\n")] = 0;
        char line_copy[MAX_LINE_LENGTH];
        strncpy(line_copy, line_arq1, sizeof(line_copy) - 1);
        line_copy[sizeof(line_copy) - 1] = '\0';

        if (line_num_arq1 % world_size == world_rank) {
            int co_curso;
            int co_grupo;
            if (parse_arq1_line(line_copy, &co_curso, &co_grupo)) {
                if (co_grupo == TARGET_CO_GRUPO) {
                    local_total_matriculated_students++;
                }
            }
        }
        line_num_arq1++;
    }
    fclose(file_arq1);

    long long global_total_matriculated_students;
    MPI_Reduce(&local_total_matriculated_students, &global_total_matriculated_students, 1, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    if (world_rank == 0) {
        printf("\n--- Resposta à Pergunta 1 ---\n");
        printf("Total de alunos matriculados no curso (CO_GRUPO %d): %lld\n", TARGET_CO_GRUPO, global_total_matriculated_students);
    }

    // --- Question 2: Qual é a porcentagem de estudante do sexo Feminino que se formaram? ---
    char filepath_arq5[256];
    snprintf(filepath_arq5, sizeof(filepath_arq5), "%smicrodados2008_arq5.txt", data_dir);

    FILE* file_arq5 = fopen(filepath_arq5, "r");
    if (file_arq5 == NULL) {
        fprintf(stderr, "Rank %d: Erro ao abrir o arquivo: %s\n", world_rank, filepath_arq5);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    char line_arq5[MAX_LINE_LENGTH];
    int local_total_students_arq5 = 0;
    int local_female_graduates = 0;
    long long line_num_arq5 = 0; 

    // Skip header line
    if (fgets(line_arq5, sizeof(line_arq5), file_arq5) == NULL) {
        fprintf(stderr, "Rank %d: Erro ao ler o cabeçalho do arquivo: %s\n", world_rank, filepath_arq5);
        fclose(file_arq5);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    while (fgets(line_arq5, sizeof(line_arq5), file_arq5) != NULL) {
        line_arq5[strcspn(line_arq5, "\n")] = 0;
        char line_copy[MAX_LINE_LENGTH];
        strncpy(line_copy, line_arq5, sizeof(line_copy) - 1);
        line_copy[sizeof(line_copy) - 1] = '\0';

        if (line_num_arq5 % world_size == world_rank) {
            int co_curso;
            char tp_sexo;
            int tp_inscricao;
            if (parse_arq5_line(line_copy, &co_curso, &tp_sexo, &tp_inscricao)) {
                int is_relevant_co_curso = 0;
                for (int i = 0; i < relevant_co_cursos_count; i++) {
                    if (relevant_co_cursos[i] == co_curso) {
                        is_relevant_co_curso = 1;
                        break;
                    }
                }
                if (is_relevant_co_curso) {
                    local_total_students_arq5++;
                    if (tp_sexo == 'F' && tp_inscricao == 0) {
                        local_female_graduates++;
                    }
                }
            }
        }
        line_num_arq5++;
    }

    fclose(file_arq5);

    int global_total_students_arq5;
    int global_female_graduates;

    MPI_Reduce(&local_total_students_arq5, &global_total_students_arq5, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&local_female_graduates, &global_female_graduates, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);

    if (world_rank == 0) {
        printf("\n--- Resposta à Pergunta 2 ---\n");
        printf("Total de estudantes (arq5, CO_GRUPO %d): %d\n", TARGET_CO_GRUPO, global_total_students_arq5);
        printf("Estudantes femininas formadas: %d\n", global_female_graduates);
        if (global_total_students_arq5 > 0) {
            double percentage = (double)global_female_graduates / global_total_students_arq5 * 100.0;
            printf("Porcentagem de estudantes femininas formadas: %.2f%%\n", percentage);
        } else {
            printf("Não há estudantes para calcular a porcentagem.\n");
        }
    }

    // --- Question 3: Qual é a porcentagem de estudantes que cursaram o ensino técnico no ensino médio? ---
    char filepath_arq24[256];
    snprintf(filepath_arq24, sizeof(filepath_arq24), "%smicrodados2008_arq24.txt", data_dir);

    FILE* file_arq24 = fopen(filepath_arq24, "r");
    if (file_arq24 == NULL) {
        fprintf(stderr, "Rank %d: Erro ao abrir o arquivo: %s\n", world_rank, filepath_arq24);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    char line_arq24[MAX_LINE_LENGTH];
    int local_total_students_arq24 = 0;
    int local_qe_i18_counts[5] = {0}; // A, B, C, D, E
    long long line_num_arq24 = 0; 

    // Skip header line
    if (fgets(line_arq24, sizeof(line_arq24), file_arq24) == NULL) {
        fprintf(stderr, "Rank %d: Erro ao ler o cabeçalho do arquivo: %s\n", world_rank, filepath_arq24);
        fclose(file_arq24);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    while (fgets(line_arq24, sizeof(line_arq24), file_arq24) != NULL) {
        line_arq24[strcspn(line_arq24, "\n")] = 0;
        char line_copy[MAX_LINE_LENGTH];
        strncpy(line_copy, line_arq24, sizeof(line_copy) - 1);
        line_copy[sizeof(line_copy) - 1] = '\0';

        if (line_num_arq24 % world_size == world_rank) {
            int co_curso;
            char qe_i18;
            if (parse_arq_question_line(line_copy, &co_curso, &qe_i18)) {
                int is_relevant_co_curso = 0;
                for (int i = 0; i < relevant_co_cursos_count; i++) {
                    if (relevant_co_cursos[i] == co_curso) {
                        is_relevant_co_curso = 1;
                        break;
                    }
                }
                if (is_relevant_co_curso) {
                    local_total_students_arq24++;
                    if (qe_i18 >= 'A' && qe_i18 <= 'E') {
                        local_qe_i18_counts[qe_i18 - 'A']++;
                    }
                }
            }
        }
        line_num_arq24++;
    }

    fclose(file_arq24);

    int global_total_students_arq24;
    int global_qe_i18_counts[5];

    MPI_Reduce(&local_total_students_arq24, &global_total_students_arq24, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&local_qe_i18_counts, &global_qe_i18_counts, 5, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);

    if (world_rank == 0) {
        printf("\n--- Resposta à Pergunta 3 ---\n");
        printf("Total de estudantes (arq24, CO_GRUPO %d): %d\n", TARGET_CO_GRUPO, global_total_students_arq24);
        printf("Detalhes de QE_I18 (Tipo de curso de ensino médio):\n");
        printf("  A: %d (Geral/Formação Geral)\n", global_qe_i18_counts[0]);
        printf("  B: %d (Profissionalizante técnico)\n", global_qe_i18_counts[1]);
        printf("  C: %d (Magistério)\n", global_qe_i18_counts[2]);
        printf("  D: %d (EJA - Educação de Jovens e Adultos)\n", global_qe_i18_counts[3]);
        printf("  E: %d (Outro)\n", global_qe_i18_counts[4]);
        
        int total_qe_i18_sum = 0;
        for(int i=0; i<5; i++) total_qe_i18_sum += global_qe_i18_counts[i];
        printf("  Somatório: %d\n", total_qe_i18_sum);

        if (global_total_students_arq24 > 0) {
            double percentage = (double)global_qe_i18_counts[1] / global_total_students_arq24 * 100.0;
            printf("Porcentagem de estudantes que cursaram ensino técnico no EM: %.2f%%\n", percentage);
        } else {
            printf("Não há estudantes para calcular a porcentagem.\n");
        }
    }

    // --- Question 4: Qual é o percentual de alunos provenientes de ações afirmativas? ---
    char filepath_arq18[256];
    snprintf(filepath_arq18, sizeof(filepath_arq18), "%smicrodados2008_arq18.txt", data_dir);

    FILE* file_arq18 = fopen(filepath_arq18, "r");
    if (file_arq18 == NULL) {
        fprintf(stderr, "Rank %d: Erro ao abrir o arquivo: %s\n", world_rank, filepath_arq18);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    char line_arq18[MAX_LINE_LENGTH];
    int local_total_students_arq18 = 0;
    int local_qe_i12_counts[6] = {0}; // A, B, C, D, E, F
    long long line_num_arq18 = 0; 

    // Skip header line
    if (fgets(line_arq18, sizeof(line_arq18), file_arq18) == NULL) {
        fprintf(stderr, "Rank %d: Erro ao ler o cabeçalho do arquivo: %s\n", world_rank, filepath_arq18);
        fclose(file_arq18);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    while (fgets(line_arq18, sizeof(line_arq18), file_arq18) != NULL) {
        line_arq18[strcspn(line_arq18, "\n")] = 0;
        char line_copy[MAX_LINE_LENGTH];
        strncpy(line_copy, line_arq18, sizeof(line_copy) - 1);
        line_copy[sizeof(line_copy) - 1] = '\0';

        if (line_num_arq18 % world_size == world_rank) {
            int co_curso;
            char qe_i12;
            if (parse_arq_question_line(line_copy, &co_curso, &qe_i12)) {
                int is_relevant_co_curso = 0;
                for (int i = 0; i < relevant_co_cursos_count; i++) {
                    if (relevant_co_cursos[i] == co_curso) {
                        is_relevant_co_curso = 1;
                        break;
                    }
                }
                if (is_relevant_co_curso) {
                    local_total_students_arq18++;
                    if (qe_i12 >= 'A' && qe_i12 <= 'F') {
                        local_qe_i12_counts[qe_i12 - 'A']++;
                    }
                }
            }
        }
        line_num_arq18++;
    }

    fclose(file_arq18);

    int global_total_students_arq18;
    int global_qe_i12_counts[6];

    MPI_Reduce(&local_total_students_arq18, &global_total_students_arq18, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&local_qe_i12_counts, &global_qe_i12_counts, 6, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);

    if (world_rank == 0) {
        printf("\n--- Resposta à Pergunta 4 ---\n");
        printf("Total de estudantes (arq18, CO_GRUPO %d): %d\n", TARGET_CO_GRUPO, global_total_students_arq18);
        printf("Detalhes de QE_I12 (Ingresso por políticas de ação afirmativa):\n");
        printf("  A: %d (Sim, por critério étnico-racial)\n", global_qe_i12_counts[0]);
        printf("  B: %d (Sim, por critério de renda)\n", global_qe_i12_counts[1]);
        printf("  C: %d (Sim, por critério de escola pública)\n", global_qe_i12_counts[2]);
        printf("  D: %d (Sim, por outros critérios)\n", global_qe_i12_counts[3]);


        int total_qe_i12_sum = 0;
        for(int i=0; i<6; i++) total_qe_i12_sum += global_qe_i12_counts[i];
        printf("  Somatório: %d\n", total_qe_i12_sum);

        if (global_total_students_arq18 > 0) {
            double percentage = (double)(global_qe_i12_counts[0] + global_qe_i12_counts[1] + global_qe_i12_counts[2] + global_qe_i12_counts[3]) / global_total_students_arq18 * 100.0;
            printf("Porcentagem de estudantes provenientes de ações afirmativas: %.2f%%\n", percentage);
        } else {
            printf("Não há estudantes para calcular a porcentagem.\n");
        }
    }

    // --- Question 5: Quantos estudantes apresentaram familiares com o curso superior concluído? ---
    char filepath_arq19[256];
    snprintf(filepath_arq19, sizeof(filepath_arq19), "%smicrodados2008_arq19.txt", data_dir);

    char filepath_arq20[256];
    snprintf(filepath_arq20, sizeof(filepath_arq20), "%smicrodados2008_arq20.txt", data_dir);

    FILE* file_arq19 = fopen(filepath_arq19, "r");
    FILE* file_arq20 = fopen(filepath_arq20, "r");

    if (file_arq19 == NULL || file_arq20 == NULL) {
        fprintf(stderr, "Rank %d: Erro ao abrir um dos arquivos (arq19 ou arq20).\n", world_rank);
        if (file_arq19) fclose(file_arq19);
        if (file_arq20) fclose(file_arq20);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    char line_arq19[MAX_LINE_LENGTH];
    char line_arq20[MAX_LINE_LENGTH];
    int local_students_with_higher_ed_family = 0;
    long long line_num_family = 0;

    // Skip header lines
    if (fgets(line_arq19, sizeof(line_arq19), file_arq19) == NULL || fgets(line_arq20, sizeof(line_arq20), file_arq20) == NULL) {
        fprintf(stderr, "Rank %d: Erro ao ler o cabeçalho de um dos arquivos (arq19 ou arq20).\n", world_rank);
        fclose(file_arq19);
        fclose(file_arq20);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    while (fgets(line_arq19, sizeof(line_arq19), file_arq19) != NULL && fgets(line_arq20, sizeof(line_arq20), file_arq20) != NULL) {
        line_arq19[strcspn(line_arq19, "\n")] = 0;
        line_arq20[strcspn(line_arq20, "\n")] = 0;

        char line_copy_19[MAX_LINE_LENGTH];
        char line_copy_20[MAX_LINE_LENGTH];
        strncpy(line_copy_19, line_arq19, sizeof(line_copy_19) - 1);
        line_copy_19[sizeof(line_copy_19) - 1] = '\0';
        strncpy(line_copy_20, line_arq20, sizeof(line_copy_20) - 1);
        line_copy_20[sizeof(line_copy_20) - 1] = '\0';

        if (line_num_family % world_size == world_rank) {
            int co_curso_19, co_curso_20;
            char qe_i13, qe_i14;
            if (parse_arq_question_line(line_copy_19, &co_curso_19, &qe_i13) && parse_arq_question_line(line_copy_20, &co_curso_20, &qe_i14)) {
                // Ensure both lines are for the same CO_CURSO and it's relevant
                int is_relevant_co_curso = 0;
                for (int i = 0; i < relevant_co_cursos_count; i++) {
                    if (relevant_co_cursos[i] == co_curso_19 && relevant_co_cursos[i] == co_curso_20) {
                        is_relevant_co_curso = 1;
                        break;
                    }
                }
                if (is_relevant_co_curso) {
                    // 'E' = Ensino superior
                    if (qe_i13 == 'E' || qe_i14 == 'E') {
                        local_students_with_higher_ed_family++;
                    }
                }
            }
        }
        line_num_family++;
    }

    fclose(file_arq19);
    fclose(file_arq20);

    int global_students_with_higher_ed_family;
    MPI_Reduce(&local_students_with_higher_ed_family, &global_students_with_higher_ed_family, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);

    if (world_rank == 0) {
        printf("\n--- Resposta à Pergunta 5 ---\n");
        printf("Estudantes com familiares (pai ou mãe) com curso superior concluído (CO_GRUPO %d): %d\n", TARGET_CO_GRUPO, global_students_with_higher_ed_family);
    }

    // --- Question 6: Quantos livros os alunos leram no ano do ENADE? ---
    char filepath_arq27[256];
    snprintf(filepath_arq27, sizeof(filepath_arq27), "%smicrodados2008_arq27.txt", data_dir);

    FILE* file_arq27 = fopen(filepath_arq27, "r");
    if (file_arq27 == NULL) {
        fprintf(stderr, "Rank %d: Erro ao abrir o arquivo: %s\n", world_rank, filepath_arq27);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    char line_arq27[MAX_LINE_LENGTH];
    int local_total_students_arq27 = 0;
    int local_qe_i21_counts[5] = {0}; // A, B, C, D, E
    long long line_num_arq27 = 0; 

    // Skip header line
    if (fgets(line_arq27, sizeof(line_arq27), file_arq27) == NULL) {
        fprintf(stderr, "Rank %d: Erro ao ler o cabeçalho do arquivo: %s\n", world_rank, filepath_arq27);
        fclose(file_arq27);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    while (fgets(line_arq27, sizeof(line_arq27), file_arq27) != NULL) {
        line_arq27[strcspn(line_arq27, "\n")] = 0;
        char line_copy[MAX_LINE_LENGTH];
        strncpy(line_copy, line_arq27, sizeof(line_copy) - 1);
        line_copy[sizeof(line_copy) - 1] = '\0';

        if (line_num_arq27 % world_size == world_rank) {
            int co_curso;
            char qe_i21;
            if (parse_arq_question_line(line_copy, &co_curso, &qe_i21)) {
                int is_relevant_co_curso = 0;
                for (int i = 0; i < relevant_co_cursos_count; i++) {
                    if (relevant_co_cursos[i] == co_curso) {
                        is_relevant_co_curso = 1;
                        break;
                    }
                }
                if (is_relevant_co_curso) {
                    local_total_students_arq27++;
                    if (qe_i21 >= 'A' && qe_i21 <= 'E') {
                        local_qe_i21_counts[qe_i21 - 'A']++;
                    }
                }
            }
        }
        line_num_arq27++;
    }

    fclose(file_arq27);

    int global_total_students_arq27;
    int global_qe_i21_counts[5];

    MPI_Reduce(&local_total_students_arq27, &global_total_students_arq27, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&local_qe_i21_counts, &global_qe_i21_counts, 5, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);

    if (world_rank == 0) {
        printf("\n--- Resposta à Pergunta 6 ---\n");
        printf("Total de estudantes (arq27, CO_GRUPO %d): %d\n", TARGET_CO_GRUPO, global_total_students_arq27);
        printf("Detalhes de QE_I21 (Livros lidos no ano do ENADE):\n");
        printf("  A: %d (Nenhum)\n", global_qe_i21_counts[0]);
        printf("  B: %d (No máximo dois)\n", global_qe_i21_counts[1]);
        printf("  C: %d (Entre três e cinco)\n", global_qe_i21_counts[2]);
        printf("  D: %d (Entre seis e oito)\n", global_qe_i21_counts[3]);
        printf("  E: %d (Mais de oito)\n", global_qe_i21_counts[4]);

        int total_qe_i21_sum = 0;
        for(int i=0; i<5; i++) total_qe_i21_sum += global_qe_i21_counts[i];
        printf("  Somatório: %d\n", total_qe_i21_sum);

        // Recalculate average books based on detailed counts
        double total_books_estimated = 
            global_qe_i21_counts[1] * 2.0 +   // B: No máximo dois (assume 2)
            global_qe_i21_counts[2] * 4.0 +   // C: Entre três e cinco (assume 4)
            global_qe_i21_counts[3] * 7.0 +   // D: Entre seis e oito (assume 7)
            global_qe_i21_counts[4] * 9.0;    // E: Mais de oito (assume 9)

        if (global_total_students_arq27 > 0) {
            double avg_books = (double)total_books_estimated / global_total_students_arq27;
            printf("Média de livros lidos por aluno (estimativa): %.2f\n", avg_books);
        } else {
            printf("Não há estudantes para calcular a média de livros.\n");
        }
    }

    // --- Question 7: Quantas horas na semana os estudantes se dedicaram aos estudos? ---
    char filepath_arq34[256];
    snprintf(filepath_arq34, sizeof(filepath_arq34), "%smicrodados2008_arq34.txt", data_dir);

    FILE* file_arq34 = fopen(filepath_arq34, "r");
    if (file_arq34 == NULL) {
        fprintf(stderr, "Rank %d: Erro ao abrir o arquivo: %s\n", world_rank, filepath_arq34);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    char line_arq34[MAX_LINE_LENGTH];
    int local_total_students_arq34 = 0;
    int local_qe_i28_counts[5] = {0}; // A, B, C, D, E
    long long line_num_arq34 = 0; 

    // Skip header line
    if (fgets(line_arq34, sizeof(line_arq34), file_arq34) == NULL) {
        fprintf(stderr, "Rank %d: Erro ao ler o cabeçalho do arquivo: %s\n", world_rank, filepath_arq34);
        fclose(file_arq34);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

    while (fgets(line_arq34, sizeof(line_arq34), file_arq34) != NULL) {
        line_arq34[strcspn(line_arq34, "\n")] = 0;
        char line_copy[MAX_LINE_LENGTH];
        strncpy(line_copy, line_arq34, sizeof(line_copy) - 1);
        line_copy[sizeof(line_copy) - 1] = '\0';

        if (line_num_arq34 % world_size == world_rank) {
            int co_curso;
            char qe_i28;
            if (parse_arq_question_line(line_copy, &co_curso, &qe_i28)) {
                int is_relevant_co_curso = 0;
                for (int i = 0; i < relevant_co_cursos_count; i++) {
                    if (relevant_co_cursos[i] == co_curso) {
                        is_relevant_co_curso = 1;
                        break;
                    }
                }
                if (is_relevant_co_curso) {
                    local_total_students_arq34++;
                    if (qe_i28 >= 'A' && qe_i28 <= 'E') {
                        local_qe_i28_counts[qe_i28 - 'A']++;
                    }
                }
            }
        }
        line_num_arq34++;
    }

    fclose(file_arq34);

    int global_total_students_arq34;
    int global_qe_i28_counts[5];

    MPI_Reduce(&local_total_students_arq34, &global_total_students_arq34, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&local_qe_i28_counts, &global_qe_i28_counts, 5, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);

    if (world_rank == 0) {
        printf("\n--- Resposta à Pergunta 7 ---\n");
        printf("Total de estudantes (arq34, CO_GRUPO %d): %d\n", TARGET_CO_GRUPO, global_total_students_arq34);
        printf("Detalhes de QE_I28 (Horas de estudo por semana):\n");
        printf("  A: %d (Nenhuma)\n", global_qe_i28_counts[0]);
        printf("  B: %d (Uma a duas)\n", global_qe_i28_counts[1]);
        printf("  C: %d (Três a cinco)\n", global_qe_i28_counts[2]);
        printf("  D: %d (Seis a oito)\n", global_qe_i28_counts[3]);
        printf("  E: %d (Mais de oito)\n", global_qe_i28_counts[4]);

        int total_qe_i28_sum = 0;
        for(int i=0; i<5; i++) total_qe_i28_sum += global_qe_i28_counts[i];
        printf("  Somatório: %d\n", total_qe_i28_sum);

        // Recalculate average study hours based on detailed counts
        double total_study_hours_estimated = 
            global_qe_i28_counts[1] * 1.5 + // B: Uma a duas (assume 1.5)
            global_qe_i28_counts[2] * 4.0 +   // C: Três a cinco (assume 4)
            global_qe_i28_counts[3] * 7.0 +   // D: Seis a oito (assume 7)
            global_qe_i28_counts[4] * 9.0;    // E: Mais de oito (assume 9)

        if (global_total_students_arq34 > 0) {
            double avg_study_hours = (double)total_study_hours_estimated / global_total_students_arq34;
            printf("Média de horas de estudo por aluno (estimativa): %.2f\n", avg_study_hours);
        } else {
            printf("Não há estudantes para calcular a média de horas de estudo.\n");
        }
    }

    free(relevant_co_cursos);
    MPI_Finalize();

    return 0;
}


