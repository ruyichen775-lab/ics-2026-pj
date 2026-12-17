#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。请补全以下六个阶段。 */
void fetch(CPU *cpu)
{
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    if (cpu->stat != AOK) return;
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);
    /* TODO: 校验指令和寄存器编码，处理 halt，读取寄存器字节和立即数，计算 valP。
       完成实现后删除下面的占位状态。 */
    uint64_t byte1;
    cpu->rA=cpu->rB=RNONE; cpu->valC=0;
    switch(cpu->icode){
        case I_HALT: 
            if(cpu->ifun) cpu->stat=INS;
            else{ cpu->stat=HLT;  cpu->valP=cpu->pc+1;     }
            return;
        
        case I_NOP:
            if(cpu->ifun) cpu->stat=INS;
            else{   cpu->valP=cpu->pc+1;     }
            return;

        case I_RRMOVQ: 
            if(cpu->ifun<0 || cpu->ifun>6){    cpu->stat=INS;    return;    }
        
            byte1=read_mem(cpu, cpu->pc+1, 1);    if(cpu->stat!=AOK) return;    //每次读内存都要检查状态。
            cpu->rA=(int)(byte1 >> 4);    cpu->rB=(int)(byte1 & 15);
        
            if(0<=cpu->rA && cpu->rA<=14 && 0<=cpu->rB && cpu->rB<=14 ){  cpu->valP=cpu->pc+2; return; }
            else {    cpu->stat=INS;    return;    }

        case I_IRMOVQ:
            if(cpu->ifun){    cpu->stat=INS;    return;    }
        
            byte1=read_mem(cpu, cpu->pc+1, 1);  if(cpu->stat!=AOK) return;
            cpu->rA=(int)(byte1 >> 4);    cpu->rB=(int)(byte1 & 15);
        
            if(cpu->rA==15 && 0<=cpu->rB && cpu->rB<=14 ){
                cpu->valC=read_mem(cpu, cpu->pc+2, 8);  if(cpu->stat!=AOK) return;
                cpu->valP=cpu->pc+10;
                return;
            }
            else {    cpu->stat=INS;    return;    }

        case I_RMMOVQ: case I_MRMOVQ:
            if(cpu->ifun){    cpu->stat=INS;    return;    }
       
            byte1=read_mem(cpu, cpu->pc+1, 1);    if(cpu->stat!=AOK) return;
            cpu->rA=(int)(byte1 >> 4);    cpu->rB=(int)(byte1 & 15);
        
            if(0<=cpu->rA && cpu->rA<=14 && 0<=cpu->rB && cpu->rB<=14 ){
                cpu->valC=read_mem(cpu, cpu->pc+2, 8);    if(cpu->stat!=AOK) return;
                cpu->valP=cpu->pc+10;
                return;
            }
            else {    cpu->stat=INS;    return;    }

        case I_ALU:
            if(cpu->ifun<0 || cpu->ifun>3){    cpu->stat=INS;    return;    }
        
            byte1=read_mem(cpu, cpu->pc+1, 1);    if(cpu->stat!=AOK) return;
            cpu->rA=(int)(byte1 >> 4);    cpu->rB=(int)(byte1 & 15);
        
            if(0<=cpu->rA && cpu->rA<=14 && 0<=cpu->rB && cpu->rB<=14 ){
                cpu->valP=cpu->pc+2;
                return;
            } 
            else {    cpu->stat=INS;    return;    }
        
        case I_JMP:
            if(cpu->ifun<0 || cpu->ifun>6){    cpu->stat=INS;    return;    }
            
            cpu->valC=read_mem(cpu, cpu->pc+1, 8);      if(cpu->stat!=AOK) return;
            cpu->valP=cpu->pc+9;
            return;
            
        case I_CALL:
            if(cpu->ifun){    cpu->stat=INS;    return;    }
            
            cpu->valC=read_mem(cpu, cpu->pc+1, 8);      if(cpu->stat!=AOK) return;
            cpu->valP=cpu->pc+9;
            return;

        case I_RET:
            if(cpu->ifun){    cpu->stat=INS;    return;    }
            cpu->valP=cpu->pc+1;
            return;

        case I_PUSHQ: case I_POPQ:
            if(cpu->ifun){    cpu->stat=INS;    return;    }

            byte1=read_mem(cpu, cpu->pc+1, 1);      if(cpu->stat!=AOK) return;
            cpu->rA=(int)(byte1 >> 4);    cpu->rB=(int)(byte1 & 15);

            if(0<=cpu->rA && cpu->rA<=14 && cpu->rB==15 ){ 
                cpu->valP=cpu->pc+2;
                return;    
            }
            else {    cpu->stat=INS;    return;    }
        default:
            cpu->stat=INS;
            return;
    }

}

void decode(CPU *cpu)
{
    /* TODO: 根据指令选择源寄存器，将读取的 值 写入 valA 和 valB。
       栈操作隐式使用 RSP，RNONE 对应的值为 0。 */

    int srcA=cpu->rA, srcB=cpu->rB; 

    // rrmovq/cmov 的 rB、irmovq 的 rA/rB、mrmovq 的 rA 不是源操作数，对应的源端口置 RNONE
    if(cpu->icode==I_RRMOVQ) srcB=RNONE;
    if(cpu->icode==I_IRMOVQ) srcA=srcB=RNONE;
    if(cpu->icode==I_MRMOVQ) srcA=RNONE;

     //注意到在fetch操作中，rA与rB在没有输入时候也默认设置为RNONE,于是只需要额外处理要使用到RSP的指令
    if(cpu->icode==I_CALL || cpu->icode==I_PUSHQ) srcB=RSP;
    if(cpu->icode==I_RET || cpu->icode==I_POPQ) srcA=srcB=RSP;    //popq时valA存放原栈指针

    cpu->valA= srcA==RNONE ? 0 : cpu->reg[srcA];
    cpu->valB= srcB==RNONE ? 0 : cpu->reg[srcB];
    return;
}

void execute(CPU *cpu)
{
    /* TODO: 选择 ALU 操作数并计算 valE。OPq 更新 ZF、SF、OF。
       条件传送和跳转使用 check_cond 计算 cnd。使用无符号运算实现 64 位回绕。 */
    //valE存放execute 阶段的结果（运算结果、内存地址或新RSP）。
    switch(cpu->icode){
        case I_HALT: case I_NOP:
            break;

        case I_RRMOVQ:
            cpu->valE=cpu->valA;
            cpu->cnd=check_cond(cpu,cpu->ifun);
            break;

        case I_IRMOVQ:
            cpu->valE=cpu->valC;
            break;

        case I_MRMOVQ:  case I_RMMOVQ:
            cpu->valE=cpu->valB+cpu->valC;
            break;

        case I_PUSHQ:  case I_CALL:  //valE都为新的待写入相应位置内存的RSP
            cpu->valE=cpu->valB-8;
            break;

        case I_POPQ: case I_RET:    //valE都为更新后的的RSP
            cpu->valE=cpu->valB+8;  
            break;

        case  I_JMP:
            cpu->cnd=check_cond(cpu,cpu->ifun);
            break;

        case I_ALU:
            //计算
            switch(cpu->ifun){
                case 0:
                    cpu->valE=cpu->valA + cpu->valB;
                    break;
                case 1:
                    cpu->valE=cpu->valB - cpu->valA;
                    break;
                case 2:
                    cpu->valE=cpu->valA & cpu->valB;
                    break;
                case 3:
                    cpu->valE=cpu->valA ^ cpu->valB;
                    break;
            }
            //修改sf,zf,of
            int sgA=(cpu->valA>>63), sgB=(cpu->valB>>63), sgE=(cpu->valE>>63);
            cpu->zf= (cpu->valE==0);
            cpu->sf= sgE;
            if(cpu->ifun==2 || cpu->ifun==3) cpu->of=0;
            else if(cpu->ifun==0) 
                cpu->of= (sgA==sgB) ?  (sgA!=sgE) : 0;
            else if(cpu->ifun==1)
                cpu->of= (sgA!=sgB) ?  (sgB!=sgE) : 0;
            
            break;
    }
    return;
}

void memory_stage(CPU *cpu)
{
    /* TODO: 根据指令访问内存。pushq 写入 valA，call 写入 valP。
       读取操作将结果写入 valM，使用 read_mem 和 write_mem 检查地址。 */ 
    cpu->valM=0;

    /*read_mem 和 write_mem 内已经会在非法地址时将cpu->stat设置为ADR，
       */
    switch(cpu->icode){
        case I_MRMOVQ:
            cpu->valM=read_mem(cpu, cpu->valE, 8);
            break;
        
        case I_RMMOVQ:   case I_PUSHQ:         //都是向valE指向的地址里面写入valA
            write_mem(cpu, cpu->valE, 8, cpu->valA);
            break;
        
        case I_CALL:
            write_mem(cpu, cpu->valE, 8, cpu->valP);    //写入下一条指令的地址
            break;
       
        case I_POPQ: case I_RET:             //都是要读取valA中旧栈指针指向位置的值
            cpu->valM=read_mem(cpu, cpu->valA, 8);
            break;
        
        default: break;                         //其它指令不访问内存
        
    }

}

void write_back(CPU *cpu)
{
    /* TODO: 选择 dstE、dstM 并写入寄存器。
       若两者均为 RSP，valM 应覆盖 valE。 */
    switch(cpu->icode){
        case I_HALT: case I_NOP:
            break;

        case I_RRMOVQ:
            if(cpu->cnd) cpu->reg[cpu->rB]=cpu->valE;
            break;

        case I_IRMOVQ:
            cpu->reg[cpu->rB]=cpu->valE;
            break;

        case I_MRMOVQ:  
            cpu->reg[cpu->rA]=cpu->valM;
            break;

        //都为RSP时，pushq压入旧值，popq从内存中提取出的值覆盖当前栈指针
        case I_POPQ: 
            cpu->reg[RSP]=cpu->valE;
            cpu->reg[cpu->rA]=cpu->valM;
            break;

        case I_PUSHQ:
            cpu->reg[RSP]=cpu->valE;
            break;
        
        case I_RET:  case I_CALL:   //都为写入更新后的栈指针
            cpu->reg[RSP]=cpu->valE;
            break;

        case I_ALU:
            cpu->reg[cpu->rB]=cpu->valE;
            break;

        default: break; 
    }
    return;
}

void update_pc(CPU *cpu)
{
    /* TODO: 按 call、条件跳转、ret 或顺序执行选择下一条指令的地址。 */
    switch(cpu->icode){
        case I_CALL:
            cpu->pc=cpu->valC;
            break;

        case I_RET:
            cpu->pc=cpu->valM;
            break;

        case I_JMP:
            cpu->pc= cpu->cnd? cpu->valC : cpu->valP;
            break;

        default:
            cpu->pc=cpu->valP;
            break;
    }
    return;
}
