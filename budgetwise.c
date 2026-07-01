/*
 BudgetWise - Console Personal Expense Tracker
 Single-file C project
 Features:
  - User registration / login (users.txt)
  - Per-user data file: data_<username>.csv
  - Add income, set monthly saving goal
  - Add / View / Edit / Delete expense records
  - Category-wise summary & remaining balance
  - ASCII bar graph visual
  - Suggestions based on spending pattern
  - Search by id, date, category
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define USER_FILE "users.txt"
#define MAX_CAT 20
#define MAX_CAT_NAME 32
#define LINE_BUF 512

typedef struct {
    int id;
    char date[11];
    char category[32];
    double amount;
} Expense;

typedef struct {
    double income;
    double goal;
    Expense *arr;
    int count;
    int capacity;
    int next_id;
} UserData;

/* Function declarations */
void clear_stdin(void);
void get_today_date(char *buf);
void pause_anykey(void);
char *build_data_filename(const char *username);

int register_user(const char *username,const char *password);
int login_user(const char *username,const char *password);
int load_user_data(const char *username,UserData *ud);
int save_user_data(const char *username,UserData *ud);

void init_userdata(UserData *ud);
void free_userdata(UserData *ud);
void ensure_capacity(UserData *ud);
void add_expense(UserData *ud,const char *date,const char *category,double amount);
int edit_expense(UserData *ud,int id,const char *newdate,const char *newcat,double newamt);
int delete_expense(UserData *ud,int id);

void menu_main(const char *username);
void menu_data(UserData *ud,const char *username);
void show_summary(UserData *ud);
void show_expenses(UserData *ud);
void ascii_bar_graph(UserData *ud);
void suggestions(UserData *ud);
void search_expenses(UserData *ud);
double total_expenses(UserData *ud);

/* ----------------- Main ----------------- */
int main() {
    char choice[8], username[64], password[64];
    printf("=== BudgetWise: Personal Expense Tracker ===\n\n");
    while(1){
        printf("1) Register\n2) Login\n3) Exit\nChoose: ");
        if(!fgets(choice,sizeof(choice),stdin)) break;
        if(choice[0]=='1'){
            printf("Enter username: ");
            if(!fgets(username,sizeof(username),stdin)) break;
            username[strcspn(username,"\n")]=0;
            printf("Enter password: ");
            if(!fgets(password,sizeof(password),stdin)) break;
            password[strcspn(password,"\n")]=0;
            if(register_user(username,password)) printf("Registered successfully.\n");
            else printf("Registration failed.\n");
        } else if(choice[0]=='2'){
            printf("Username: ");
            if(!fgets(username,sizeof(username),stdin)) break;
            username[strcspn(username,"\n")]=0;
            printf("Password: ");
            if(!fgets(password,sizeof(password),stdin)) break;
            password[strcspn(password,"\n")]=0;
            if(login_user(username,password)){
                printf("Login successful. Welcome %s!\n",username);
                menu_main(username);
            } else printf("Login failed.\n");
        } else break;
        printf("\n");
    }
    printf("Goodbye!\n");
    return 0;
}

/* ----------------- Utilities ----------------- */
void clear_stdin(void){int c;while((c=getchar())!='\n'&&c!=EOF){}}
void pause_anykey(void){printf("Press Enter to continue..."); clear_stdin();}
void get_today_date(char *buf){
    time_t t=time(NULL);
    struct tm *tm=localtime(&t);
    sprintf(buf,"%04d-%02d-%02d",tm->tm_year+1900,tm->tm_mon+1,tm->tm_mday);
}
char *build_data_filename(const char *username){
    size_t n=strlen(username)+16;
    char *s=(char*)malloc(n);
    if(!s) return NULL;
    snprintf(s,n,"data_%s.csv",username);
    return s;
}

/* ----------------- User files ----------------- */
int register_user(const char *username,const char *password){
    FILE *f=fopen(USER_FILE,"a+");
    if(!f) return 0;
    char line[256];
    rewind(f);
    while(fgets(line,sizeof(line),f)){
        char u[128],p[128];
        if(sscanf(line,"%127[^:]:%127s",u,p)==2 && strcmp(u,username)==0){
            fclose(f); return 0;
        }
    }
    fprintf(f,"%s:%s\n",username,password); fclose(f);

    char *fname=build_data_filename(username);
    if(fname){
        FILE *df=fopen(fname,"w");
        if(df){fprintf(df,"income,goal,nextid\n0,0,1\n"); fclose(df);}
        free(fname);
    }
    return 1;
}

int login_user(const char *username,const char *password){
    FILE *f=fopen(USER_FILE,"r");
    if(!f) return 0;
    char line[256];
    while(fgets(line,sizeof(line),f)){
        char u[128],p[128];
        if(sscanf(line,"%127[^:]:%127s",u,p)==2 && strcmp(u,username)==0 && strcmp(p,password)==0){
            fclose(f); return 1;
        }
    }
    fclose(f); return 0;
}

int load_user_data(const char *username,UserData *ud){
    char *fname=build_data_filename(username);
    if(!fname) return 0;
    FILE *f=fopen(fname,"r");
    if(!f){free(fname); return 0;}
    init_userdata(ud);
    char line[LINE_BUF];
    if(!fgets(line,sizeof(line),f)){fclose(f); free(fname); return 0;}
    if(fgets(line,sizeof(line),f)){
        double inc=0,goal=0; int nextid=1;
        sscanf(line,"%lf,%lf,%d",&inc,&goal,&nextid);
        ud->income=inc; ud->goal=goal; ud->next_id=nextid;
    }
    while(fgets(line,sizeof(line),f)){
        int id; char date[16],cat[64]; double amt;
        line[strcspn(line,"\n")]=0;
        if(sscanf(line,"%d,%15[^,],%63[^,],%lf",&id,date,cat,&amt)==4){
            add_expense(ud,date,cat,amt); ud->arr[ud->count-1].id=id;
        }
    }
    fclose(f); free(fname); return 1;
}

int save_user_data(const char *username,UserData *ud){
    char *fname=build_data_filename(username);
    if(!fname) return 0;
    FILE *f=fopen(fname,"w");
    if(!f){free(fname); return 0;}
    fprintf(f,"income,goal,nextid\n%.2f,%.2f,%d\n",ud->income,ud->goal,ud->next_id);
    for(int i=0;i<ud->count;i++){
        Expense *e=&ud->arr[i];
        fprintf(f,"%d,%s,%s,%.2f\n",e->id,e->date,e->category,e->amount);
    }
    fclose(f); free(fname); return 1;
}

/* ----------------- UserData ----------------- */
void init_userdata(UserData *ud){ud->income=0; ud->goal=0; ud->count=0; ud->capacity=8; ud->arr=(Expense*)malloc(sizeof(Expense)*ud->capacity); ud->next_id=1;}
void free_userdata(UserData *ud){if(ud->arr) free(ud->arr); ud->arr=NULL; ud->count=ud->capacity=0;}
void ensure_capacity(UserData *ud){if(ud->count>=ud->capacity){ud->capacity*=2; ud->arr=(Expense*)realloc(ud->arr,sizeof(Expense)*ud->capacity);}}
void add_expense(UserData *ud,const char *date,const char *category,double amount){ensure_capacity(ud); Expense e; e.id=ud->next_id++; strncpy(e.date,date?date:"0000-00-00",sizeof(e.date)-1); e.date[sizeof(e.date)-1]=0; strncpy(e.category,category,sizeof(e.category)-1); e.category[sizeof(e.category)-1]=0; e.amount=amount; ud->arr[ud->count++]=e;}
int edit_expense(UserData *ud,int id,const char *newdate,const char *newcat,double newamt){for(int i=0;i<ud->count;i++){if(ud->arr[i].id==id){if(newdate) strncpy(ud->arr[i].date,newdate,sizeof(ud->arr[i].date)-1); if(newcat) strncpy(ud->arr[i].category,newcat,sizeof(ud->arr[i].category)-1); ud->arr[i].amount=newamt; return 1;}} return 0;}
int delete_expense(UserData *ud,int id){for(int i=0;i<ud->count;i++){if(ud->arr[i].id==id){for(int j=i;j<ud->count-1;j++) ud->arr[j]=ud->arr[j+1]; ud->count--; return 1;}} return 0;}
double total_expenses(UserData *ud){double s=0; for(int i=0;i<ud->count;i++) s+=ud->arr[i].amount; return s;}

/* ----------------- Menus & Features ----------------- */
void menu_main(const char *username){
    UserData ud; if(!load_user_data(username,&ud)) init_userdata(&ud);
    char opt[8];
    while(1){
        printf("\n--- Main Menu ---\n1) View / Edit Data\n2) Add Expense\n3) Show Summary & Suggestions\n4) Search / Edit / Delete Expense\n5) Save & Logout\nChoose: ");
        if(!fgets(opt,sizeof(opt),stdin)) break;
        if(opt[0]=='1') menu_data(&ud,username);
        else if(opt[0]=='2'){
            char date[16],cat[64],amtbuf[64]; printf("Date (YYYY-MM-DD) or leave blank for today: "); fgets(date,sizeof(date),stdin); date[strcspn(date,"\n")]=0; if(strlen(date)==0) get_today_date(date);
            printf("Category: "); fgets(cat,sizeof(cat),stdin); cat[strcspn(cat,"\n")]=0; if(strlen(cat)==0) strncpy(cat,"Other",sizeof(cat));
            printf("Amount: "); fgets(amtbuf,sizeof(amtbuf),stdin); double amt=atof(amtbuf); add_expense(&ud,date,cat,amt); printf("Expense added with ID %d\n",ud.next_id-1);
        } else if(opt[0]=='3'){show_summary(&ud); suggestions(&ud); ascii_bar_graph(&ud);}
        else if(opt[0]=='4') search_expenses(&ud);
        else if(opt[0]=='5'){save_user_data(username,&ud); printf("Saved. Logging out...\n"); break;}
        else printf("Invalid.\n");
    }
    free_userdata(&ud);
}

void menu_data(UserData *ud,const char *username){
    char opt[8]; while(1){
        printf("\n--- Data Menu ---\n1) View income & goal\n2) Set income\n3) Set saving goal\n4) Show expenses\n5) Back\nChoose: ");
        if(!fgets(opt,sizeof(opt),stdin)) break;
        if(opt[0]=='1'){printf("Income: %.2f\nGoal: %.2f\nTotal expenses: %.2f\nRemaining: %.2f\n",ud->income,ud->goal,total_expenses(ud),ud->income-total_expenses(ud));}
        else if(opt[0]=='2'){char buf[64]; printf("Enter monthly income: "); fgets(buf,sizeof(buf),stdin); ud->income=atof(buf); printf("Income set to %.2f\n",ud->income);}
        else if(opt[0]=='3'){char buf[64]; printf("Enter saving goal: "); fgets(buf,sizeof(buf),stdin); ud->goal=atof(buf); printf("Goal set to %.2f\n",ud->goal);}
        else if(opt[0]=='4') show_expenses(ud); else break;
    }
}

void show_expenses(UserData *ud){
    if(ud->count==0){printf("No expenses recorded.\n"); return;}
    printf("\nID   Date       Category           Amount\n---- ---------- ------------------ -------\n");
    for(int i=0;i<ud->count;i++) printf("%-4d %-10s %-18s %8.2f\n",ud->arr[i].id,ud->arr[i].date,ud->arr[i].category,ud->arr[i].amount);
    printf("----\nTotal: %.2f\n",total_expenses(ud));
}

void ascii_bar_graph(UserData *ud){
    if(ud->count==0){printf("No data to plot.\n"); return;}
    char cats[MAX_CAT][MAX_CAT_NAME]; double vals[MAX_CAT]; int catcount=0;
    for(int i=0;i<ud->count;i++){int found=-1; for(int j=0;j<catcount;j++){if(strcmp(ud->arr[i].category,cats[j])==0){found=j; break;}}
        if(found>=0) vals[found]+=ud->arr[i].amount; else{if(catcount<MAX_CAT){strncpy(cats[catcount],ud->arr[i].category,MAX_CAT_NAME-1); cats[catcount][MAX_CAT_NAME-1]=0; vals[catcount]=ud->arr[i].amount; catcount++;}}}
    double maxv=0,total=0; for(int i=0;i<catcount;i++){if(vals[i]>maxv) maxv=vals[i]; total+=vals[i];}
    printf("\nCategory Spending Bar Chart:\n");
    for(int i=0;i<catcount;i++){int bars=(int)((vals[i]/(maxv>0?maxv:1))*40); printf("%-15s | %7.2f | ",cats[i],vals[i]); for(int k=0;k<bars;k++) putchar('#'); printf("\n");}
    printf("Total spent: %.2f, Income: %.2f, Remaining: %.2f\n",total,ud->income,ud->income-total);
}

void suggestions(UserData *ud){
    if(ud->count==0){printf("No expenses recorded.\n"); return;}
    char cats[MAX_CAT][MAX_CAT_NAME]; double vals[MAX_CAT]; int catcount=0;
    for(int i=0;i<ud->count;i++){int found=-1; for(int j=0;j<catcount;j++){if(strcmp(ud->arr[i].category,cats[j])==0){found=j; break;}}
        if(found>=0) vals[found]+=ud->arr[i].amount; else{if(catcount<MAX_CAT){strncpy(cats[catcount],ud->arr[i].category,MAX_CAT_NAME-1); cats[catcount][MAX_CAT_NAME-1]=0; vals[catcount]=ud->arr[i].amount; catcount++;}}}
    double total=total_expenses(ud); printf("\n--- Suggestions ---\n");
    if(ud->income<=0){printf("Set your monthly income first.\n"); return;}
    double remain=ud->income-total; if(remain<0) printf("Overspending by %.2f!\n",-remain); else printf("You have %.2f remaining.\n",remain);
    for(int i=0;i<catcount;i++){double pct=(total>0)?(vals[i]/total*100):0; if(pct>=40) printf("High spending in '%s' (%.2f%%)\n",cats[i],pct); else if(pct>=20) printf("Moderate spending in '%s' (%.2f%%)\n",cats[i],pct);}
    if(ud->goal>0){double needsave=ud->income-ud->goal; if(needsave<0) printf("Goal %.2f > income %.2f\n",ud->goal,ud->income); else{if(total>needsave) printf("Reduce spending by %.2f to meet goal.\n",total-needsave); else printf("On track for goal!\n");}}
    else printf("Set a monthly saving goal.\n");
}

void search_expenses(UserData *ud){
    char opt[8];
    while(1){
        printf("\n-- Search/Edit/Delete --\n1) Show all\n2) By category\n3) By date\n4) Edit by ID\n5) Delete by ID\n6) Back\nChoose: ");
        if(!fgets(opt,sizeof(opt),stdin)) break;
        if(opt[0]=='1') show_expenses(ud);
        else if(opt[0]=='2'){char cat[64]; printf("Category: "); fgets(cat,sizeof(cat),stdin); cat[strcspn(cat,"\n")]=0; int found=0; printf("ID   Date       Category           Amount\n---- ---------- ------------------ -------\n"); for(int i=0;i<ud->count;i++){if(strcmp(ud->arr[i].category,cat)==0){printf("%-4d %-10s %-18s %8.2f\n",ud->arr[i].id,ud->arr[i].date,ud->arr[i].category,ud->arr[i].amount); found++;} } if(!found) printf("No results.\n");}
        else if(opt[0]=='3'){char date[32]; printf("Date: "); fgets(date,sizeof(date),stdin); date[strcspn(date,"\n")]=0; int found=0; printf("ID   Date       Category           Amount\n---- ---------- ------------------ -------\n"); for(int i=0;i<ud->count;i++){if(strcmp(ud->arr[i].date,date)==0){printf("%-4d %-10s %-18s %8.2f\n",ud->arr[i].id,ud->arr[i].date,ud->arr[i].category,ud->arr[i].amount); found++;}} if(!found) printf("No results.\n");}
        else if(opt[0]=='4'){char buf[64]; printf("ID to edit: "); fgets(buf,sizeof(buf),stdin); int id=atoi(buf); int found=0; for(int i=0;i<ud->count;i++){if(ud->arr[i].id==id){char d[16],c[64],a[32]; printf("New date: "); fgets(d,sizeof(d),stdin); d[strcspn(d,"\n")]=0; printf("New category: "); fgets(c,sizeof(c),stdin); c[strcspn(c,"\n")]=0; printf("New amount: "); fgets(a,sizeof(a),stdin); double amt=atof(a); edit_expense(ud,id,d,c,amt); printf("Edited.\n"); found=1; break;} } if(!found) printf("ID not found.\n");}
        else if(opt[0]=='5'){char buf[32]; printf("ID to delete: "); fgets(buf,sizeof(buf),stdin); int id=atoi(buf); if(delete_expense(ud,id)) printf("Deleted.\n"); else printf("ID not found.\n");}
        else break;
    }
}

void show_summary(UserData *ud){
    printf("\n--- Summary ---\nIncome: %.2f\nGoal: %.2f\nTotal Expenses: %.2f\nRemaining: %.2f\n",ud->income,ud->goal,total_expenses(ud),ud->income-total_expenses(ud));
}

