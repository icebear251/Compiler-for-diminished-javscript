#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "codegen.h"
#include "symtbl.h"

#define MAX_DISM_ADDR 65535
/* Global for the DISM output file */
FILE *fout;
/* Global to remember the next unique label number to use */
unsigned int labelNumber = 0;

typedef enum{
    R0,
    R1,// this will store the return val
    R2,// this will be the num that operates on things
    R3,
    R4,
    HP,
    SP,
    FP
}Register;

void codeGenExpr(ASTree *t, int classNumber, int methodNumber);
void codeGenExprs(ASTree *expList, int classNumber, int methodNumber);

int getVardeclIndex(char* str,int classNumber, int methodnum){
    VarDecl* STlist;
    int varnum,i;
    if(classNumber<0){
        STlist=mainBlockST;
        varnum=numMainBlockLocals;
    }
    else{
        STlist=classesST[classNumber].varList;
        varnum=classesST[classNumber].numVars;
    }

    for(i=0;i<varnum;i++){
        if(!strcmp(STlist[i].varName,str)){
            return i;
        }
    }
}

void cwrite(char * instruct,char * comment, ...){
    //rapper funciton for vfoutf to write to file with comment
    char temp[1024];
    char temp2[10]="; ";
    strcpy(temp,instruct);
    strcat(temp,temp2);
    strcat(temp,comment);
    strcat(temp,"\n");
    va_list args;
    va_start(args,comment);
    vfprintf(fout,temp,args);
    va_end(args);
}

void write(char * instruct, ...){
    //rapper funciton for vfoutf to write to file
    char temp[1024];
    char temp2[10]=";\n";
    strcpy(temp,instruct);
    strcat(temp,temp2);
    va_list args;
    va_start(args,instruct);
    vfprintf(fout,temp,args);
    va_end(args);
}


/* Print a message and exit under an exceptional condition */
void internalCGerror(char *msg){
    fprintf(stderr,"%s",msg);
    exit(-1);
}
// /* Using the global classesST, calculate the total number of fields,
// including inherited fields, in an object of the given type */
int getNumObjectFields(int type){
    return classesST[type].numVars;
}
// /* Generate code that increments the stack pointer */
void incSP(){
    int numlocal=labelNumber;
    cwrite("\tmov 0 0","incSP gen");
    write("mov %i 1",R2);
    write("add %i %i %i",SP,SP,R2);
    write("blt %i %i #endCheck%i",HP,SP,numlocal);
    write("mov %i 66",R1);
    write("hlt %i",R1);
    write("#endCheck%i: mov 0 0",numlocal);
    labelNumber++;
}
/* Generate code that decrements the stack pointer */
void decSP(){
    int numlocal=labelNumber;
    cwrite("\tmov 0 0","incSP gen");
    write("mov %i 1",R2);
    write("sub %i %i %i",SP,SP,R2);
    write("blt %i %i #endCheck%i",HP,SP,numlocal);
    write("mov %i 66",R1);
    write("hlt %i",R1);
    write("#endCheck%i: mov 0 0",numlocal);
    labelNumber++;
}

void peekSP(){
    incSP();
    write("lod %i %i 0",R1,SP);
    write("ptn %i",R1);
    decSP();
}
// /* Output code to check for a null value at the top of the stack.
// If the top stack value (at M[SP+1]) is null (0), the DISM code
// output will halt. */
void checkNullDereference(){
    int numlocal= labelNumber;
    cwrite("\tmov 0 0","check null derefence");
    write("lod %i %i 1",R1, SP);
    write("blt %i %i #endNullCheck%i",R0, R1, numlocal);
    write("mov %i 88",R1);
    write("hlt %i",R1);
    write("#endNullCheck%i: mov 0 0",numlocal);
    labelNumber++;
}
/* Generate DISM code for the given single expression, which appears
in the given class and method (or main block).
If classNumber < 0 then methodNumber may be anything and we assume
we are generating code for the program's main block. */
void codeGenExpr(ASTree *t, int classNumber, int methodNumber){
    VarDecl *STlist;
    int temp,type,i,numlocal,varnum;
    switch (t->typ)
    {
    //dot exprs 
    case DOT_ASSIGN_EXPR:
        cwrite("\tmov 0 0","dot assign start");
        codeGenExpr(t->children->next->next->data,classNumber,methodNumber);
        codeGenExpr(t->children->data,classNumber,methodNumber);
        checkNullDereference();
        write("lod %i %i 2",R1,SP);
        write("lod %i %i 1",R2,SP);
        write("str %i %i %i",R2,-(t->staticMemberNum+2),R1);
        incSP();

        break;
    case DOT_ID_EXPR:
        codeGenExpr(t->children->data,classesST[t->staticClassNum].varList[t->staticMemberNum].type,methodNumber);
        cwrite("\tmov 0 0","dot ID start");
        checkNullDereference();
        cwrite("lod %i %i 1","loads pointer to stack",R1,SP);
        write("lod %i %i %i",R1,R1,-(t->staticMemberNum+2));
        write("str %i 1 %i",SP,R1);
    break;    
    case DOT_METHOD_CALL_EXPR:
        numlocal=labelNumber;
        labelNumber++;
        cwrite("\tmov 0 0","dot method call start");
        write("mov %i #methcallreturn%i",R1,numlocal);
        write("str %i 0 %i",SP,R1);
        decSP();
        codeGenExpr(t->children->data,classNumber,methodNumber);
        
        write("mov %i %i",R1,t->staticClassNum);
        write("str %i 0 %i",SP,R1);
        decSP();
        write("mov %i %i",R1,t->staticMemberNum);
        write("str %i 0 %i",SP,R1);
        decSP();
        codeGenExpr(t->children->next->next->data,classNumber,methodNumber);
        write("jmp %i #VTABLE",R0);
        write("#methcallreturn%i: mov 0 0",numlocal);
    break;
    case METHOD_CALL_EXPR:
        cwrite("\tmov 0 0","method call start");
        numlocal=labelNumber;
        labelNumber++;
        write("mov %i #methcallreturn%i",R1,numlocal);
        write("str %i 0 %i",SP,R1);
        decSP();
        codeGenExpr(t->children->data,classNumber,methodNumber);
        
        write("mov %i %i",R1,t->staticClassNum);
        write("str %i 0 %i",SP,R1);
        decSP();
        write("mov %i %i",R1,t->staticMemberNum);
        write("str %i 0 %i",SP,R1);
        decSP();
        codeGenExpr(t->children->next->next->data,classNumber,methodNumber);
        write("jmp %i #VTABLE",R0);
        write("#methcallreturn%i: mov 0 0",numlocal);
    break;

    //case THIS_EXPR:
    //break;
    //base types
    case NAT_LITERAL_EXPR:
        //lods nat into stack from AST tree
        cwrite("\tmov 0 0","nat lit gen");
        write("mov %i %i",R2,t->natVal);
        write("str %i 0 %i",SP,R2);
        decSP();
    break;

    case NULL_EXPR:
        //lods 0 into stack
        cwrite("\tmov 0 0","NULL lit gen");
        write("mov %i 0",R2,t->natVal);
        write("str %i 0 %i",SP,R2);
        decSP();
    break;

    case NEW_EXPR:
        //finds number of stack
        type=classNameToNumber(t->children->data->idVal);
        cwrite("\tmov 0 0","new expr gen");
        write("mov %i 1",R1);
        //this creates the vars in the class vardecl
        for(i=0;i<getNumObjectFields(type);i++){
            write("str %i 0 %i",HP,R0);
            write("add %i %i %i",HP, HP, R1);
        }
        //this stores the type and pushes address to stack
        write("mov %i %i",R2,type);
        write("str %i 0 %i",HP,R2);
        write("add %i %i %i",HP, HP, R1);
        write("str %i 0 %i",SP,HP);
        decSP();
    break;
    case ID_EXPR:
        //calls AST_ID
        codeGenExpr(t->children->data,classNumber,methodNumber);
    break;
    case AST_ID:
        //sets ST list to look in correctly
        if(classNumber<0){
            STlist=mainBlockST;
            varnum=numMainBlockLocals;
        }
        else{
            STlist=classesST[classNumber].varList;
            varnum=classesST[classNumber].numVars;
        }
        cwrite("\tmov 0 0","AST_ID expr gen");
        //this finds the vardecl num and looks there
            for(i=0;i<varnum;i++){
                if(!strcmp(t->idVal,STlist[i].varName)){
                    write("lod %i %i %i",R1, FP, -(i+1));
                    break;
               }

            }
        write("str %i 0 %i",SP,R1);
        decSP();
    break;

    //algebra
    case PLUS_EXPR:
        //load R1 and R2
        codeGenExpr(t->children->data,classNumber,methodNumber);
        codeGenExpr(t->children->next->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","plus gen");
        write("lod %i %i 1",R2,SP); 
        write("lod %i %i 2",R1,SP);    
        //calculate
        write("add %i %i %i",R1,R1,R2);
        //store
        write("str %i 2 %i",SP,R1);
        incSP();        
    break;
    case MINUS_EXPR:
        //load R1 and R2
        codeGenExpr(t->children->data,classNumber,methodNumber);
        codeGenExpr(t->children->next->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","minus expr gen");
        write("lod %i %i 1",R2,SP); 
        write("lod %i %i 2",R1,SP);    
        //calculate
        write("sub %i %i %i",R1,R1,R2);
        //store
        write("str %i 2 %i",SP,R1);
        incSP();        
    break;
    case TIMES_EXPR:
        //load R1 and R2
        codeGenExpr(t->children->data,classNumber,methodNumber);
        codeGenExpr(t->children->next->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","times expr gen");
        write("lod %i %i 1",R2,SP); 
        write("lod %i %i 2",R1,SP);    
        //calculate
        write("mul %i %i %i",R1,R1,R2);
        //store
        write("str %i 2 %i",SP,R1);
        incSP();    
    break;
    //boolean algebra
    case EQUALITY_EXPR:
        //load R1 and R2
        numlocal=labelNumber;
        labelNumber++;
        codeGenExpr(t->children->data,classNumber,methodNumber);
        codeGenExpr(t->children->next->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","equal expr gen");
        write("lod %i %i 2",R1,SP);    
        write("lod %i %i 1",R2,SP); 
        //calculate
        cwrite("beq %i %i #eq%i","checks equality",R1,R2,numlocal);
        write("mov %i 0",R1);
        write("jmp %i #eqEnd%i",R0,numlocal);
        cwrite("#eq%i: mov 0 0"," is equal",numlocal);
        write("mov %i 1",R1);
        write("#eqEnd%i: mov 0 0",numlocal);
        cwrite("str %i 2 %i"," stores result",SP,R1);
        incSP();
    break;
    case OR_EXPR:
        numlocal=labelNumber;
        labelNumber++;
        //checks first condtional
        cwrite("\tmov 0 0","arg 1 in OR");
        codeGenExpr(t->children->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","or expr genpart 1");
        incSP();
        write("mov %i 1;",R1);
        write("lod %i %i 0",R2,SP);  
        cwrite("blt %i %i #orEnd%i","sees if first arg is 1",R0,R2,numlocal);
        //checks second conditional
        cwrite("\tmov 0 0","arg 2 in OR");
        codeGenExpr(t->children->next->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","or expr gen part 2");
        incSP();
        write("mov %i 1",R1);
        write("lod %i %i 0",R2,SP);  
        cwrite("blt %i %i #orEnd%i"," sees if second arg is 1",R0,R2,numlocal);
        // if both false case
        write("mov %i 0",R1);
        //push to stack
        write("#orEnd%i: mov 0 0",numlocal);
        write("str %i 0 %i",SP,R1);
        decSP();
        break;
    case LESS_THAN_EXPR:
        //load R1 and R2
        numlocal=labelNumber;
        labelNumber++;
        codeGenExpr(t->children->data,classNumber,methodNumber);
        codeGenExpr(t->children->next->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","less than gen");
        write("lod %i %i 2",R1,SP);    
        write("lod %i %i 1",R2,SP); 
        //calculate
        cwrite("blt %i %i #less%i","checks equality",R1,R2,numlocal);
        write("mov %i 0",R1);
        write("jmp %i #lessEnd%i",R0,numlocal);
        cwrite("#less%i: mov 0 0"," is greater",numlocal);
        write("mov %i 1",R1);
        write("#lessEnd%i: mov 0 0",numlocal);
        cwrite("str %i 2 %i"," stores result",SP,R1);
        incSP();
    break;

    break;
    case NOT_EXPR:
        numlocal=labelNumber;
        labelNumber++;
        codeGenExpr(t->children->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","not expr gen");
        incSP();
        write("lod %i %i 0", R1, SP);
        write("beq %i %i #notTrue%i",R1,R0,numlocal);
            write("mov %i 0",R1);
            write("jmp %i #notEnd%i",R0,numlocal);
        write("#notTrue%i: mov 0 0",numlocal);
            write("mov %i 1",R1);
        write("#notEnd%i: mov 0 0",numlocal);
        write("str %i 0 %i",SP,R1);
        decSP();
        break;

// funtions
    case ASSERT_EXPR:
        numlocal=labelNumber;
        labelNumber++;
        printf("%i\n",numlocal);
        codeGenExpr(t->children->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","assert expr gen");
        incSP();
        write("lod %i %i 0", R1, SP);
        write("blt %i %i #assertEnd%i",R0,R1,numlocal);
            write("mov 1 55");
            write("hlt 1");
        write("#assertEnd%i: mov 0 0",numlocal);
        write("str %i 0 %i",SP,R1);
        decSP();
    
    break;

    case PRINT_EXPR:
        codeGenExpr(t->children->data,classNumber,methodNumber);
        cwrite("\tmov 0 0","print expr gen");
        write("lod %i %i 1", R1, SP);
        write("ptn %i",R1);
        
    break;

    case READ_EXPR:
        cwrite("\tmov 0 0","read expr start");
        write("rdn %i",R1);
        write("str %i 0 %i",SP,R1);
        decSP();
    break;
    case ASSIGN_EXPR:
    
    temp=getVardeclIndex(t->children->data->idVal,classNumber,methodNumber);
    cwrite("\tmov 0 0","assign expr gen");
    codeGenExpr(t->children->next->data, classNumber, methodNumber);
    write("lod %i %i 1",R1, SP);
    write("str %i %i %i",FP,-(temp+1),R1);
    break;

//control logic
    case WHILE_EXPR:
        numlocal=labelNumber;
        labelNumber++;
        cwrite("\tmov 0 0","while expr gen");
        write("#loop%i: mov 0 0;",numlocal);
        codeGenExpr(t->children->data,classNumber,methodNumber);
        write("str %i 1 %i",R1, SP);
        write("beq %i %i #loopExit%i",R1,R0,numlocal);
        codeGenExprs(t->children->next->data,classNumber,methodNumber);
        incSP();
        write("jmp 0 #loop%i",numlocal);
        write("#loopExit%i: mov 0 0",numlocal);
        
    break;

    case IF_THEN_ELSE_EXPR:
        numlocal=labelNumber;
        labelNumber++;
        codeGenExpr(t->children->data,classNumber,methodNumber);
        incSP();
        cwrite("\tmov 0 0","if else expr gen");
        write("lod %i %i 0",R1,SP);
        write("beq %i %i #ifZero%i",R1,R0,numlocal);
        codeGenExprs(t->children->next->data,classNumber,methodNumber);
        write("jmp 0 #endIf%i",numlocal);
        write(" #ifZero%i: mov 0 0",numlocal);
        codeGenExprs(t->children->next->next->data,classNumber,methodNumber);
        write("#endIf%i: mov 0 0",numlocal);
    break;

    default:
        printf("error undefine token\n");
        break;
    }
}
// /* Generate DISM code for an expression list, which appears in
// the given class and method (or main block).
// If classNumber < 0 then methodNumber may be anything and we assume
// we are generating code for the program's main block. */
void codeGenExprs(ASTree *expList, int classNumber, int methodNumber){
    ASTList *curr_child=expList->children;
 
    while(curr_child !=NULL){
        codeGenExpr(curr_child->data,classNumber,methodNumber);
        incSP();
        curr_child=curr_child->next;
    }
}
// /* Generate DISM code as the prologue to the given method or main
// block. If classNumber < 0 then methodNumber may be anything and we
// assume we are generating code for the program's main block. */
void genPrologue(int classNumber, int methodNumber){
    VarDecl *STlist;
    int i,varnum;
    if (classNumber<0){
        STlist=mainBlockST;
        varnum=numMainBlockLocals;
    }
    else{
        STlist=classesST[classNumber].methodList[methodNumber].localST;
        varnum=classesST[classNumber].methodList[methodNumber].numLocals;
    }
    cwrite("mov 0 0","gen proloogue");
    decSP();
    for(i=0;i<varnum;i++){
        write("str %i 0 1",SP);
        decSP();
    }
    if(classNumber>0){
        cwrite("str %i 0 %i","stores old frame pointer",SP,FP);
        decSP();
        cwrite("add %i %i %i","this updates frame pointer",FP,SP,varnum+7);
    }

}
// /* Generate DISM code as the epilogue to the given method or main
// block. If classNumber < 0 then methodNumber may be anything and we
// assume we are generating code for the program's main block. */
void genEpilogue(int classNumber, int methodNumber){
    if(classNumber<0){
        write("hlt 0");
    }
    else{
        cwrite("add %i %i %i","stores FP in R2",R2,FP,R0);
        cwrite("add %i %i %i","stores SP in R1",R1,SP,R0);
        write("str %i 1 %i",FP,R1);
        write("mov %i 1",R3);
        write("add %i %i %i",SP,R3,R2);
        cwrite("str %i 0 %i","gets adress to jump back to",R1,R2);
        write("jmp %i 0",R1);
    }
}
// /* Generate DISM code for the given method or main block.
// If classNumber < 0 then methodNumber may be anything and we assume
// we are generating code for the program's main block. */
void genBody(int classNumber, int methodNumber){
    if(classNumber<0){
        codeGenExprs(mainExprs,-1,-1);

    }
    else{
        codeGenExprs(classesST[classNumber].methodList[methodNumber].bodyExprs,classNumber,methodNumber);
    }
}
// /* Map a given (1) static class number, (2) a method number defined
// in that class, and (3) a dynamic object's type to:
// (a) the dynamic class number and (b) the dynamic method number that
// actually get called when an object of type (3) dynamically invokes
// method (2).
// This method assumes that dynamicType is a subtype of staticClass. */
void getDynamicMethodInfo(int staticClass, int staticMethod,
int dynamicType, int *dynamicClassToCall, int *dynamicMethodToCall){
    int i;
    int currclass=dynamicType;
    char * statMethodname=classesST[staticClass].methodList[staticMethod].methodName;

    while(currclass!=0||currclass<0){
        for(i=0; i<classesST[currclass].numMethods;i++){
            if(!strcmp(statMethodname,classesST[currclass].methodList[i].methodName)){
                *dynamicClassToCall=currclass;
                *dynamicMethodToCall=i;
                return;
            }
        }
        currclass=classesST[currclass].superclass;
    }
}
// /* Emit code for the program's vtable, beginning at label #VTABLE.
// The vtable jumps (i.e., dispatches) to code based on
// (1) the dynamic calling object's address (at M[SP+4]),
// (2) the calling object's static type (at M[SP+3]), and
// (3) the static method number (at M[SP+2]). */
void genVTable(){
    int i,j;
    int maxMethNum=0;
    //find max method number
    for(i=0;i<numClasses;i++){
        if(classesST[i].numMethods>maxMethNum){
            maxMethNum=classesST[i].numMethods;
        }
    }
    write("#VTABLE: mov 0 0");

    write("lod %i %i 3",R1,SP);
    write("mov %i %i",R2,maxMethNum);
    write("mul %i %i %i",R1,R1,R2);
    write("lod %i %i 2",R2,SP);
    write("add %i %i %i",R1, R1, R2);
    write("mov %i 2",R2);
    write("mul %i %i %i",R1, R1, R2);
    write("mov %i #classMethodStart",R2);
    write("add %i %i %i",R1,R1,R2);
    write("jmp %i 0",R1);

    write("#classMethodStart: mov 0 0");
    for(i=0;i<numClasses;i++){
        for(j=0;j<classesST[i].numMethods;j++){
            if(j<classesST[i].numMethods){
            write("mov %i #C%iM%i",R1,i,j);
            write("jmp %i 0",R1);
            }
            else{
                write("mov %i 99",R1);
                write("hlt %i",R1);
            }
        }
    }


};


void generateDISM(FILE *outputFile){
    int i,j;
     fout = outputFile;
     // printf("test\n");
     if (outputFile==NULL)
         internalCGerror("Error: file could not be opened");
     //init dj code's stack
     cwrite("mov %i %i"," init fram pointer",FP,MAX_DISM_ADDR);
     cwrite("mov %i %i","init stack pointer",SP,MAX_DISM_ADDR);
     cwrite("mov %i 1"," init heap pointer",HP);
     cwrite("mov %i 0"," init 0",R0);
     //main block code gen
     genPrologue(-1,-1);
     
     genBody(-1,-1);
     //peekSP();
     genEpilogue(-1,-1);
    //  genVTable();
    //  for(i=0;i<numClasses;i++){
    //     printf("classnum:%i\n",i);
    //     for (j=0;j<classesST[i].numMethods;i++){
    //         printf("method number: %i\n",j);
    //         write("#C%iM%i: mov 0 0");
    //         genPrologue(i,j);
    //         printf("here\n");
    //         genBody(i,j);
    //         genEpilogue(i,j);
    //     }
    //  }
      printf("fin\n");
}