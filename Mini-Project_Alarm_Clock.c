#include "MK64F12.h"
 
#define MASK(x) (1UL << x)
 
const uint8_t seg_val[10] = {0xC0, 0xF9, 0xA4, 0xB0, 0x99, 0x92, 0x82, 0xF8, 0x80, 0x90}; // byte for display number 0-9
const uint8_t seg_pos[4] = {0xF1, 0xF2, 0xF4, 0xF8}; // byte for indicate position of digit
void LED_init(void); // initial function
void Buzzer_init(void);
void SW_init(void);
void Segment_init(void);
void Timer_init(void);
void Interrupt_init(void);
 
void FTM0_IRQHandler(void); // Interrupt function
void PORTB_IRQHandler(void);
 
void segment_send(uint8_t val, uint8_t seg); // 7 Segment function
void shift(uint8_t val);
void displaySegment(int min, int sec);
void setTime(int copy[], int actual[]);
void delayMs(int n);
int triger, mode = 0, post = 0;
int clock_ms = 0;
int clock[2] = {0,0};
int temp[2] = {0,0};
int alarm[2] = {-1,-1};
int main(){
	LED_init(); // call initial function
	Buzzer_init();
	SW_init();
	Segment_init();
	Timer_init();
	Interrupt_init();
	while (1){
 
		displaySegment(clock[1], clock[0]); // Alway display time
 
		if(clock[0] == 0){ // mini alarm when overflow 1 minute
			triger++;
			if(triger == 1){
				PTA->PDDR |= MASK(1);
				delayMs(40);
				PTA->PDDR &= ~MASK(1);
			}
		}
 
		if(clock[1] == alarm[1] & clock[0] == alarm[0]){ // Buzzer alarm 
			mode = -1;
			while(mode == -1){
				displaySegment(clock[1], clock[0]);
				PTA->PDDR |= MASK(1);
				PTD->PCOR = 0xF;
				delayMs(200);
				PTA->PDDR &= ~MASK(1);
				PTD->PSOR = 0xF;
				delayMs(20);
				PTA->PDDR |= MASK(1);
				PTD->PCOR = 0xF;
				delayMs(200);
				PTA->PDDR &= ~MASK(1);
				PTD->PSOR = 0xF;
				delayMs(400);
			}
		}
	}
}
 
void LED_init(void){
	SIM->SCGC5 |= SIM_SCGC5_PORTD_MASK; /* enable clock to Port*/
	PORTD->PCR[1] = PORT_PCR_MUX(1);	/* make as GPIO */
	PORTD->PCR[3] = PORT_PCR_MUX(1);
	PORTD->PCR[2] = PORT_PCR_MUX(1);
	PORTD->PCR[0] = PORT_PCR_MUX(1);
	PTD->PDDR |= (MASK(1)|MASK(3)|MASK(2)|MASK(0)); /* make as output pin */
	PTD->PDOR |= (MASK(1)|MASK(3)|MASK(2)|MASK(0)); // 1101
}
void Buzzer_init(void){
	SIM->SCGC5 |= SIM_SCGC5_PORTA_MASK; /* enable clock to Port*/
	PORTA->PCR[1] = PORT_PCR_MUX(1);	/* make as GPIO */
	PTA->PDDR &= ~MASK(1);
}
 
void SW_init(void){
	SIM->SCGC5 |= SIM_SCGC5_PORTB_MASK; /* enable clock to Port*/
	PORTB->PCR[3] = PORT_PCR_MUX(1);	/* make as GPIO */
	PORTB->PCR[10] = PORT_PCR_MUX(1);
	PORTB->PCR[11] = PORT_PCR_MUX(1);
	PTB->PDDR &= ~(MASK(3)|MASK(10)|MASK(11)); /* make as input pin */
}
void Segment_init(void){
	SIM->SCGC5 |= SIM_SCGC5_PORTB_MASK;
	SIM->SCGC5 |= SIM_SCGC5_PORTC_MASK;
	PORTB->PCR[23] = PORT_PCR_MUX(1); /* Latch pin */
	PORTC->PCR[3] = PORT_PCR_MUX(1);  /* Clock pin */
	PORTC->PCR[12] = PORT_PCR_MUX(1); /* Data pin */
	PTB->PDDR |= MASK(23); /* Set PORT OUTPUT to pin to segment*/
	PTC->PDDR |= MASK(3) | MASK(12);
 
}
void Timer_init(void){
	SIM->SCGC6 |= SIM_SCGC6_FTM0_MASK;	  /* enable clock to FTM0 */
	SIM->SOPT2 |= SIM_SOPT2_PLLFLLSEL(0); /* use MCGFLLCLK as timer counter clock (default) */
	FTM0->SC = 0x00;					  /* disable timer while configuring & clear TOF */
	FTM0->CNTIN = 0x0600;					  /* initial value for FTM0 counter */
	FTM0->MOD = 0xFFFF;					  /* max modulo value */
	FTM0->CONTROLS[6].CnSC = FTM_CnSC_MSA_MASK | FTM_CnSC_ELSA_MASK;
	FTM0->CONTROLS[6].CnV = FTM0->CNT + 319; // 1 ms
	FTM0->SC = FTM_SC_PS(6);			  /*** set prescaler = 128 (PS = 0x07) ***/
	FTM0->SC |= FTM_SC_TOIE_MASK;
	FTM0->SC |= FTM_SC_CLKS(1); /* enable timer free-running mode */
}
void Interrupt_init(void){
	__disable_irq();
	PORTB->PCR[3] &= ~PORT_PCR_IRQC_MASK;
	PORTB->PCR[10] &= ~PORT_PCR_IRQC_MASK;
	PORTB->PCR[3] |= PORT_PCR_IRQC(0xA);
	PORTB->PCR[10] |= PORT_PCR_IRQC(0xA);
	NVIC_EnableIRQ(FTM0_IRQn);
	NVIC_EnableIRQ(PORTB_IRQn);
	NVIC_SetPriority(FTM0_IRQn, 1);
	NVIC_SetPriority(PORTB_IRQn, 2);
	__enable_irq();
}
void FTM0_IRQHandler(void){
    if(!(++clock_ms % 5)){ // Countting time
        clock_ms = 0;
        if(!(++clock[0] % 60)){
            triger = 0;
            clock[0] = 0;
            clock[1] = (clock[1]+1) % 60;
        } 
    }
		if(mode == 0){ // Bling LED1
			if(clock_ms == 0){
				PTD->PCOR = MASK(1);
			}else if(clock_ms == 3){
				PTD->PSOR = MASK(1);
			}
		}else{
			PTD->PSOR = MASK(1);
		}
	FTM0_SC &= ~FTM_SC_TOF_MASK;
}
void PORTB_IRQHandler(void){
	if((PTB->PDIR & MASK(3)) == 0){ // check interrupt SW1
		while((PTB->PDIR & MASK(3)) == 0); // wait until press over
		mode++;
	}else if((mode > 0) & ((PTB->PDIR & MASK(10)) == 0)){ // check interrupt SW2
		while((PTB->PDIR & MASK(10)) == 0); // wait until press over
		post = 1;
		if(mode == 1){
      temp[0] = clock[0]; // copy clock time to temp variable
      temp[1] = clock[1];
      setTime(temp, clock);
    }else{
      alarm[0] = clock[0]; // copy clock time to temp variable
      alarm[1] = clock[1];
      setTime(temp, alarm);
    }
	}
	if(mode == 1){
		PTD->PCOR = MASK(3);
		PTD->PSOR = MASK(2);
	}else if (mode == 2){
		PTD->PCOR = MASK(2);
		PTD->PSOR = MASK(3);
	}else{
		PTD->PSOR = MASK(2)|MASK(3);
		mode = 0;
	}
	PORTB->ISFR |= MASK(3)|MASK(10);
}
void setTime(int copy[], int actual[]){	
  while ((PORTB->ISFR & MASK(3)) == 0){ // loop until get press SW1
 
		if(post){ // Display position value when edit time
      displaySegment(copy[1], actual[0]);
    }else{
      displaySegment(actual[1], copy[0]);
    }
 
		if ((PTB->PDIR & MASK(11)) == 0){ // Increace time by 1 when get press SW3
			while ((PTB->PDIR & MASK(11)) == 0);
        copy[post] = (copy[post] + 1) % 60;
		}
 
		if ((PTB->PDIR & MASK(10)) == 0){ // Save edit and switch position when get press SW2
			while ((PTB->PDIR & MASK(10)) == 0);
			actual[post] = copy[post];
			post = !post;
		}
	}
	mode++; // change mode
}
void segment_send(uint8_t val, uint8_t seg){
	PTB->PDOR &= ~MASK(23); // LATCH PIN , Send signal to start transmition
	shift(val);
	shift(seg);
	PTB->PDOR |= MASK(23); // transmitted
}
void shift(uint8_t val){
	for (int i = 0; i < 8; i++){
		if ((val & 0x80) != 0){ // Check MSB bit
			PTC->PDOR |= MASK(12);
		}else{
			PTC->PDOR &= ~MASK(12);
		}
		val <<= 1;
		PTC->PDOR |= MASK(3); // Generate clock
		PTC->PDOR &= ~MASK(3);
	}
}
 
void displaySegment(int min, int sec){
	segment_send(seg_val[min / 10], seg_pos[0]);
	segment_send(seg_val[min % 10] & ~(1 << 7), seg_pos[1]);
	segment_send(seg_val[sec / 10], seg_pos[2]);
	segment_send(seg_val[sec % 10], seg_pos[3]);
}
 
void delayMs(int n){
	for (int i = 0; i < n; i++){
		while((FTM0->CONTROLS[6].CnSC & FTM_CnSC_CHF_MASK) == 0);
		FTM0->CONTROLS[6].CnSC &= ~FTM_CnSC_CHF_MASK;
		FTM0->CONTROLS[6].CnV = FTM0->CNT + 319; // 1ms
	}
}