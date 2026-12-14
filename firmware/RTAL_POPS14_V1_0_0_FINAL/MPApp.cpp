// SPDX-License-Identifier: GPL-3.0-only
#include <Arduino.h>
#include <driver/i2s_std.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <new>
#include <initializer_list>
#include "MPPerformance.h"
#include <freertos/queue.h>
#include <stdio.h>
#include "Board.h"
#include "MPSerialDebug.h"
#include "POPS14Splash.h"
#include "MPAdapter.h"
#include "MPControlStorage.h"
#include "MPWorkflow.h"
#include "MPPatternUI.h"
#include "MPLearnStore.h"
#include "DT_MidiTransport.h"
#include "DT_PerfStats.h"
#include "MPBench.h"
#include "MPAudit.h"
#if defined(ARDUINO_USB_MODE) && ARDUINO_USB_MODE == 0
#include "USB.h"
#include "USBMIDI.h"
static USBMIDI usbMidi("RTAL POPS-14");
static bool usbReady=false;
#define MP_USB 1
#else
#define MP_USB 0
#endif
bool rtalSerialDebug = (RTAL_SERIAL_DEBUG != 0); // setup, then Core 0 control only
static constexpr uint32_t RATE=44100, FRAMES=256, BUDGET=FRAMES*1000000u/RATE;
static constexpr int PIN_BCLK=16,PIN_WS=15,PIN_DOUT=7,PIN_MIDI_RX=17,PIN_MIDI_TX=18;
static i2s_chan_handle_t tx_chan=nullptr;
static QueueHandle_t commands=nullptr;
static MPAdapter synth;
static MPControlStorage *controlStorage=nullptr;
static TaskHandle_t audioHandle=nullptr,controlHandle=nullptr,libraryHandle=nullptr;
static const char *bootFailure=nullptr;
static MPFXSettings desiredFX{};
static MPClock midiClock; static MPLearn midiLearn; static MPMidiInputState midiInput;
static bool clockStartPending=false,phaseActive=false;
static bool extClock=false,recordArm=false,learnArmed=false,txEnable=false;
static lv_obj_t *advInfo,*advLength,*advLockLabel[2],*advLockSlider[2],*advLearnStatus;
static bool advRefreshing=false;
static uint8_t learnVoice=0,learnParam=0,perfStep=0;
static lv_obj_t *perfInfo,*perfClockLabel,*fxLabel[6],*fxSlider[6],*fxModeBtn,*fxStatusLabel;
static bool fxRefreshing=false;
struct MPTxHit {uint8_t v,vel;}; static QueueHandle_t txHits=nullptr;
static uint32_t txDrops=0,txDue[14]{};static bool txActive[14]{},txRunning=false;
static uint32_t nextClock=0;static bool txAudioEnabled=false;
static void audioHit(uint8_t v,uint8_t vel){if(__atomic_load_n(&txAudioEnabled,__ATOMIC_RELAXED)){MPTxHit h{v,vel};if(xQueueSend(txHits,&h,0)!=pdTRUE)__atomic_add_fetch(&txDrops,1,__ATOMIC_RELAXED);}}

// One outstanding bulk recall; ordered in the same FIFO as normal commands.
// Producer owns the mailbox until enqueue; audio releases after copying.
static MPPrepared recallMailbox;
static bool recallPending=false;
static uint32_t kitApplied=0,patternApplied=0,performanceApplied=0,songApplied=0;
 static bool patternRejected=false;
 static bool audioPerformancePending=false,audioSongPending=false;
 static bool audioPatternPending=false; // audio owner only
 static bool uiRecallPending=false,uiPatternPending=false; // control owner, holds mailbox until acknowledgement
 static MPRecordKind uiRecallKind=MP_KIT;
 static bool uiPerformancePending(){return uiPatternPending&&(uiRecallKind==MP_PERFORMANCE||uiRecallKind==MP_SONG);}
 static uint8_t uiRecallSlot=0; static char uiRecallName[24]{};
 static MPWorkflow workflow;
 static int loadedKitSlot=-1; static char loadedKitName[24]="DEFAULT";
 static uint32_t saveRevision=0;
 static bool recallBusy(){return uiRecallPending||__atomic_load_n(&recallPending,__ATOMIC_ACQUIRE);}

// One in-flight storage request. Core 0 control publishes state=1; the
// lower-priority Core 0 worker publishes state=2. Control consumes to state=0.
enum LibraryOp : uint8_t { LIB_LOAD,LIB_SAVE,LIB_CHECK,LIB_NAME };
struct LibraryJob {LibraryOp op;MPRecordKind kind;unsigned slot;MPStore::Result result;uint32_t elapsedUs=0,stack=0;bool liveQuantized=false;};
static LibraryJob libraryJob{},deferredLibraryJob{};
static bool deferredLibrary=false;
static uint32_t libraryState=0;
static bool libraryBusy(){return __atomic_load_n(&libraryState,__ATOMIC_ACQUIRE)!=0;}
static void libraryTask(void*){for(;;){ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
 if(__atomic_load_n(&libraryState,__ATOMIC_ACQUIRE)!=1)continue;
 auto &st=*controlStorage;int64_t start=esp_timer_get_time();
 libraryJob.result=libraryJob.op==LIB_SAVE?st.store.save(libraryJob.kind,libraryJob.slot,st.loadedProject):st.store.load(libraryJob.kind,libraryJob.slot,st.loadedProject);
 libraryJob.elapsedUs=uint32_t(esp_timer_get_time()-start);libraryJob.stack=uxTaskGetStackHighWaterMark(nullptr);
 __atomic_store_n(&libraryState,2,__ATOMIC_RELEASE);
}}
static MPSong desiredSong{};
static uint8_t heardSongPos=0,heardSongRepeat=0;
static MPRecordKind libraryKind=MP_KIT;
static uint8_t librarySlot[4]={8,0,0,0},songCursor=0,nameCursor=0;
static char libraryName[24]="UNTITLED";
static bool nameEdited=false;
static uint32_t browseAt=0;
static int loadedSlot[4]={-1,-1,-1,-1};
static char loadedName[4][24]{};
static void syncBrowseName(){if(nameEdited)return;const auto &e=controlStorage->names.entries[libraryKind][librarySlot[libraryKind]];memset(libraryName,0,24);strncpy(libraryName,e.name[0]?e.name:"UNTITLED",23);nameCursor=0;}
static void browseChanged(){nameEdited=false;syncBrowseName();browseAt=millis();}
static void browserService();
static void browserServiceImpl(){
 if(libraryBusy()||recallBusy()||uint32_t(millis()-browseAt)<180)return;
 auto k=libraryKind;auto slot=librarySlot[k];if(controlStorage->names.entries[k][slot].status!=255)return;
 libraryJob={LIB_NAME,k,slot,MPStore::INVALID};__atomic_store_n(&libraryState,1,__ATOMIC_RELEASE);xTaskNotifyGive(libraryHandle);
}
static lv_obj_t *libKindLabel,*libSlotLabel,*libNameLabel,*libEditLabel,*libStatus,*loadedKitLabel,*songInfo,*songEntry,*songEnableLabel,*songStatus,*songPlayBtn,*songPlayLabel;
static char libMessage[64]="Select slot / KIT live";

// Core 0 only: GUI, MIDI and console share one producer and one settings model.
static MPSettings desired;
static uint8_t editVar=0,editTrack=0,editPage=0,editVel=110;
static bool editAccent=false;
static uint8_t heardVar=0,heardStep=255,heardNext=0; // copied under statsMux
static lv_obj_t *modeBtn,*modeLabel,*varBtn[4],*lengthLabel,*chainLabel,*seqPlayBtn,*seqPlayLabel,*runLabel;
static bool patternVisible=false,patEditView=false,patSelectStep=false;
static lv_obj_t *patGrid,*patEditor,*patViewLabel,*patGroupBtn[4],*patRowBtn[4],*patRowLabel[4],*patNumber[16],*patPageLabel[2],*patVelLabel[2],*patAccentBtn[2],*patMuteBtn[2],*patSoloBtn[2],*patSwingLabel[2],*patTrackLabel,*patSelectLabel,*patProbLabel,*patRatLabel,*patDetailLabel,*patProbBtn,*patRatBtn,*patVelBtn[2];
struct PatCellUI {lv_obj_t *button,*label,*bar; uint32_t key=0xffffffffu;};
static PatCellUI patGridCell[4][16],patEditCell[16];
static uint8_t patLastGroup=255,patMasterColumn=255,patAudibleVar=255;
// Reject a cell gesture if an asynchronous MIDI/recall changed its edit target.
static uint8_t patShownVar=255,patShownPage=255,patShownTrack=255;
static bool patShownEdit=false,patShownSelect=false;
static uint32_t patContext=0,patPressContext=0;
static lv_obj_t *patPressTarget=nullptr;


static uint8_t visiblePage=0,soundVoice=0,mixerBank=0,midiDesignVoice=0;
static void browserService(){if(visiblePage==6)browserServiceImpl();}
static MPDesignValues desiredDesign[MP_VOICES]{};
static lv_obj_t *soundTrackLabel,*soundSlider[MP_PARAM_COUNT],*soundLabel[MP_PARAM_COUNT],*soundSelect[14],*mixerBankLabel;
static lv_obj_t *mixName[7],*mixLevel[7],*mixPan[7],*mixMute[7],*mixSolo[7],*mixValue[7];
static bool designRefreshing=false,origRefreshing=false;

static int32_t mix[FRAMES*2], pcm[FRAMES*2];
static portMUX_TYPE statsMux=portMUX_INITIALIZER_UNLOCKED;
static DTPerfStats stats;
// Core 0 owns lifecycle/control counters; audio observes active only under statsMux.
static bool auditActive=false;
static MPAuditWindow auditWindow;
static int64_t auditStartUs=0;
static uint32_t auditDrops=0,auditTxBase=0,auditKitBase=0,auditPatternBase=0,auditPerformanceBase=0,auditSongBase=0;
static uint32_t auditNameIO=0,auditNameErrors=0,auditNameMax=0;
static uint32_t auditIO=0,auditIOErrors=0,auditIOMax=0;
static uint32_t hits=0, stepCount=0, activeMask=0, drops=0, clipped=0;
static int32_t phaseFrames=0;
static bool dirty=true;
// Bench mailbox: Core 0 publishes the saved stopped project and duration before state=1.
// Core 1 owns the workload and report, publishing ready with release/acquire ordering.
static uint32_t benchState=0,benchAbort=0,benchReady=0,benchBlocks=0;
static MPBenchReport benchReport;
static unsigned benchCase=0,benchWarm=0;static bool benchStarted=false,benchWaiting=false;
static int64_t benchStartUs=0;
static MPBenchReport benchLocal;
static bool benchBusy(){return __atomic_load_n(&benchState,__ATOMIC_ACQUIRE)!=0;}
static void benchNext(unsigned id){benchCase=id;benchWarm=MP_BENCH_WARM;benchWaiting=false;benchLocal=MPBenchReport{};benchLocal.id=id;benchLocal.delay=synth.fx.delayBuffer!=nullptr;mpBenchSetup(synth,id);}
// Runs at an audio block boundary; only called by the audio task.
static bool benchBeforeBlock(){if(__atomic_load_n(&benchState,__ATOMIC_ACQUIRE)!=1)return false;
 if(!benchStarted){benchStarted=true;synth.seqOut=nullptr;benchNext(0);}
 if(__atomic_load_n(&benchAbort,__ATOMIC_ACQUIRE)||(benchWaiting&&!__atomic_load_n(&benchReady,__ATOMIC_ACQUIRE)&&benchCase+1==MP_BENCH_CASES)){
  mpRecall(synth,recallMailbox);synth.seqOut=audioHit;benchStarted=benchWaiting=false;__atomic_store_n(&benchState,2,__ATOMIC_RELEASE);return false;
 }
 if(benchWaiting&&!__atomic_load_n(&benchReady,__ATOMIC_ACQUIRE))benchNext(benchCase+1);
 return true;
}
static void benchAfterBlock(int64_t start,uint32_t dsp,uint32_t pre,uint32_t total,uint32_t writeUs,bool fail,bool shortTx,uint32_t clip,uint32_t rails,uint32_t peak,uint32_t active){
 if(benchWaiting)return;
 if(benchWarm){--benchWarm;benchLocal.warmMiss+=pre>=BUDGET;benchLocal.warmTX+=fail||shortTx;return;}
 if(!benchLocal.window.timing.blocks)benchStartUs=start;
 benchLocal.window.add(dsp,pre,total,writeUs,fail,shortTx,clip,rails,peak,active,BUDGET);
 if(benchLocal.window.timing.blocks==benchBlocks){benchLocal.elapsedUs=esp_timer_get_time()-benchStartUs;benchLocal.stack=uxTaskGetStackHighWaterMark(nullptr);benchReport=benchLocal;benchWaiting=true;__atomic_store_n(&benchReady,1,__ATOMIC_RELEASE);}
}
static void memoryReport(const char *tag){MP_DEBUG_PRINTF("MEM | tag=%s internal=%u internal_min=%u internal_largest=%u dma=%u dma_largest=%u psram=%u psram_min=%u psram_largest=%u\n",tag,unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_free_size(MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL)),unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL)),unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM)),unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)));}

static lv_obj_t *navBtn[10],*navPerfLabel;
static lv_obj_t *screenPages[11], *keyBtn[10], *keyLabel[10], *sectionBtn[2], *playBtn, *playLabel,*sliders[6],*sliderLabel[6],*padBtn[14],*statusLabel,*sysLabel;
static uint32_t litUntil[14]{}; static bool padLit[14]{};
static const char *sliderNames[]={"TEMPO","VOLUME","BALANCE","QUIJADA","GUIRO","TAMB."};
static bool enqueue(const MPCommand &c){if(xQueueSend(commands,&c,0)==pdTRUE)return true;++drops;if(auditActive)++auditDrops;return false;}
static bool change(const MPSettings &s){if(!mpValid(s))return false;if(uiPerformancePending()&&!mpSameKitSettings(s,desired)){dirty=true;return false;}MPCommand c{};c.type=MP_SETTINGS;c.settings=s;c.preserveKit=uiPerformancePending();if(!enqueue(c)){dirty=true;return false;}if(s.volume!=desired.volume||s.balance!=desired.balance||s.qu!=desired.qu||s.gu!=desired.gu||s.ta!=desired.ta)workflow.kit();if(s.tempo!=desired.tempo)workflow.pattern();if(s.keys!=desired.keys||s.section!=desired.section||s.mode!=desired.mode)workflow.project();desired=s;dirty=true;return true;}
static bool seqEdit(const MPSeqEdit &e){if(uiPatternPending){MP_DEBUG_PRINTLN("PATTERN QUEUED / EDIT LOCKED");return false;}if(!mpSeqEditValid(e))return false;if((e.op==SEQ_LOCK_LEVEL||e.op==SEQ_LOCK_PAN)&&e.value!=255&&!mpFindLock(controlStorage->editPattern,e.v,e.t,e.s)){bool free=false;for(auto l:controlStorage->editPattern.locks)if(l.v==255){free=true;break;}if(!free){MP_DEBUG_PRINTLN("LOCK TABLE FULL");return false;}}MPCommand c{};c.type=MP_SEQ_EDIT;c.edit=e;if(!enqueue(c)){dirty=true;return false;}mpEditPattern(controlStorage->editPattern,e);if(e.op==SEQ_MUTE||e.op==SEQ_SOLO)workflow.kit();else workflow.pattern();if(e.op==SEQ_VARIATION){editVar=e.v;editPage=0;perfStep=0;}if(editPage>=controlStorage->editPattern.length[editVar]/16)editPage=0;if(perfStep>=controlStorage->editPattern.length[editVar])perfStep=editPage*16;dirty=true;return true;}
static bool designChange(unsigned voice,unsigned param,int value){
 if(uiPerformancePending()){dirty=true;return false;}
 if(!mpParamAvailable(voice,param)||value<MP_PARAMS[param].lo||value>MP_PARAMS[param].hi){dirty=true;return false;}
 MPDesignValues d=desiredDesign[voice];if(d.p[param]==value)return true;d.p[param]=value;MPCommand c{};c.type=MP_DESIGN_EDIT;
 if(!mpMakeDesignEdit(voice,d,c.design)||!enqueue(c)){dirty=true;return false;}desiredDesign[voice]=d;workflow.kit();dirty=true;return true;
}
static void designReset(unsigned voice){if(uiPerformancePending()){dirty=true;return;}MPCommand c{};if(voice==MP_VOICES){c.type=MP_DESIGN_RESET_ALL;if(enqueue(c)){for(auto &d:desiredDesign)d=MPDesignValues{};workflow.kit();}}
 else if(voice<MP_VOICES){c.type=MP_DESIGN_EDIT;mpMakeDesignEdit(voice,MPDesignValues{},c.design);if(enqueue(c)){desiredDesign[voice]=MPDesignValues{};workflow.kit();}}dirty=true;}
static bool fxChange(const MPFXSettings &s){if(uiPerformancePending()){dirty=true;return false;}if(!mpFXValid(s))return false;MPCommand c{};c.type=MP_FX;c.fx=s;if(!enqueue(c)){dirty=true;return false;}desiredFX=s;workflow.kit();dirty=true;return true;}
static void setMode(uint8_t mode){if(mode==desired.mode)return;MPSettings x=desired;x.mode=mode;x.playing=0;if(change(x)){clockStartPending=false;phaseActive=false;}}
static void trigger(uint8_t v,uint8_t vel){MPCommand c{};c.type=MP_PAD;c.voice=v;c.velocity=vel;enqueue(c);}
static void recordHit(uint8_t v,uint8_t vel){if(recordArm&&!uiPatternPending&&desired.mode&&desired.playing){uint8_t var,step;portENTER_CRITICAL(&statsMux);var=heardVar;step=heardStep;portEXIT_CRITICAL(&statsMux);if(var<4&&step<64)seqEdit({SEQ_CELL,var,v,uint8_t(step%mpTrackLength(controlStorage->editPattern,var,v)),vel});}trigger(v,vel);}
static void panic(){clockStartPending=false;phaseActive=false;MPCommand c{};c.type=MP_STOP_ALL;if(enqueue(c)){desired.playing=0;dirty=true;}}
static esp_err_t setupI2S(){
 i2s_chan_config_t chcfg=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);chcfg.dma_desc_num=6;chcfg.dma_frame_num=FRAMES;
 esp_err_t err=i2s_new_channel(&chcfg,&tx_chan,nullptr);if(err!=ESP_OK)return err;i2s_std_config_t cfg={};
 cfg.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(RATE);cfg.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_STEREO);
 cfg.gpio_cfg.mclk=I2S_GPIO_UNUSED;cfg.gpio_cfg.bclk=(gpio_num_t)PIN_BCLK;cfg.gpio_cfg.ws=(gpio_num_t)PIN_WS;cfg.gpio_cfg.dout=(gpio_num_t)PIN_DOUT;cfg.gpio_cfg.din=I2S_GPIO_UNUSED;
 err=i2s_channel_init_std_mode(tx_chan,&cfg);
 if(err!=ESP_OK){i2s_del_channel(tx_chan);tx_chan=nullptr;}
 return err; // reserve DMA now; enable only after GUI and both tasks are ready
}
static void audioTask(void*){
 while(!ulTaskNotifyTake(pdTRUE,portMAX_DELAY)){} // boot gate; no audio until setup succeeds
 for(;;){int64_t start=esp_timer_get_time();MPCommand c;for(int n=0;n<64&&xQueueReceive(commands,&c,0)==pdTRUE;n++){
 if(c.type==MP_RECALL||c.type==MP_RECALL_KIT){
  if(c.type==MP_RECALL_KIT){mpRecallKit(synth,recallMailbox);__atomic_add_fetch(&kitApplied,1,__ATOMIC_RELEASE);}else mpRecall(synth,recallMailbox);
  __atomic_store_n(&recallPending,false,__ATOMIC_RELEASE);
 }else if(c.type==MP_RECALL_PATTERN||c.type==MP_RECALL_PERFORMANCE||c.type==MP_RECALL_SONG){
  // Validated bank; immutable mailbox until boundary/STOP and acknowledgement.
  audioPerformancePending=c.type==MP_RECALL_PERFORMANCE;audioSongPending=c.type==MP_RECALL_SONG;
  audioPatternPending=audioSongPending?mpQueueSong(synth,recallMailbox):audioPerformancePending?mpQueuePerformance(synth,recallMailbox):synth.seq.queuePattern(recallMailbox.project.pattern,recallMailbox.project.variation);
  if(!audioPatternPending){audioPerformancePending=audioSongPending=false;__atomic_store_n(&patternRejected,true,__ATOMIC_RELEASE);__atomic_store_n(&recallPending,false,__ATOMIC_RELEASE);}
 }else synth.command(c);
 }
 bool wasBench=__atomic_load_n(&benchState,__ATOMIC_ACQUIRE)==1;bool bench=benchBeforeBlock();if(bench||wasBench)start=esp_timer_get_time(); // exclude case setup/restore from measured render interval
 int64_t d=esp_timer_get_time();synth.render(mix,FRAMES);
 uint32_t dsp=esp_timer_get_time()-d;
 uint32_t clip=0,active=0,rails=0,peak=0;for(unsigned i=0;i<FRAMES*2;i++){int32_t x=mix[i];if(x>32767||x<-32768)clip++;pcm[i]=mpToI2S(x);if(bench){int32_t q=pcm[i]/65536;rails+=q==32767||q==-32768;uint32_t a=q<0?uint32_t(-q):uint32_t(q);if(a>peak)peak=a;}}
 for(unsigned i=0;i<MP_VOICES;i++)if(synth.engine.v[i].active)active|=1u<<i;
 uint32_t h=mp_take_hits(&synth.engine),step=synth.state.mode?synth.seq.steps:synth.engine.steps;
 uint8_t sv=synth.seq.variation,ss=synth.state.mode?synth.seq.current:255,nv=synth.seq.nextVariation();
 uint32_t work=esp_timer_get_time()-start;size_t written=0;int64_t writeStart=esp_timer_get_time();esp_err_t e=i2s_channel_write(tx_chan,pcm,sizeof(pcm),&written,100); // IDF API timeout in milliseconds
 uint32_t total=esp_timer_get_time()-start;bool err=e!=ESP_OK||written!=sizeof(pcm);
 if(bench){benchAfterBlock(start,dsp,work,total,uint32_t(esp_timer_get_time()-writeStart),e!=ESP_OK,written!=sizeof(pcm),clip,rails,peak,active);if(err)vTaskDelay(1);continue;}
 portENTER_CRITICAL(&statsMux);stats.record(dsp,work,total,err,BUDGET);
 if(auditActive) auditWindow.record(dsp,work,total,uint32_t(total-uint32_t(writeStart-start)),e!=ESP_OK,written!=sizeof(pcm),clip,active,synth.state.mode,synth.state.playing,synth.fx.delayBuffer&&synth.fx.settings.delay&&synth.fx.settings.phaser&&synth.fx.settings.reverb,BUDGET);
 hits|=h;stepCount=step;heardVar=sv;heardStep=ss;heardNext=nv;heardSongPos=synth.seq.songPos;heardSongRepeat=synth.seq.songRepeat;phaseFrames=int32_t(synth.seq.phaseError/65536);activeMask=active;clipped+=clip;portEXIT_CRITICAL(&statsMux);
 if(audioPatternPending&&!synth.seq.pendingPattern&&!synth.pendingPerformance){audioPatternPending=false;if(audioSongPending)__atomic_add_fetch(&songApplied,1,__ATOMIC_RELEASE);else if(audioPerformancePending)__atomic_add_fetch(&performanceApplied,1,__ATOMIC_RELEASE);else __atomic_add_fetch(&patternApplied,1,__ATOMIC_RELEASE);audioPerformancePending=audioSongPending=false;__atomic_store_n(&recallPending,false,__ATOMIC_RELEASE);}
 if(err)vTaskDelay(1);
 }
}
static lv_obj_t *labelAt(lv_obj_t *p,const char *t,int x,int y){lv_obj_t *l=lv_label_create(p);lv_label_set_text(l,t);lv_obj_set_pos(l,x,y);return l;}
static void buttonGuardCB(lv_event_t *e){
 if(!Board::acceptTouchAction())lv_event_stop_processing(e);
}
static void addButtonAction(lv_obj_t *b,lv_event_cb_t cb,lv_event_code_t event,void *id){
 lv_obj_add_event_cb(b,buttonGuardCB,event,nullptr);
 lv_obj_add_event_cb(b,cb,event,id);
}
static lv_obj_t *buttonAt(lv_obj_t *p,const char *t,int x,int y,int w,int h,lv_event_cb_t cb,uintptr_t id,lv_obj_t **out=nullptr){
 lv_obj_t *b=lv_btn_create(p);lv_obj_set_pos(b,x,y);lv_obj_set_size(b,w,h);lv_obj_clear_flag(b,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_bg_color(b,lv_color_hex(0x39454b),0);lv_obj_set_style_radius(b,4,0);lv_obj_set_style_pad_all(b,0,0);
 lv_obj_t *l=lv_label_create(b);lv_label_set_text(l,t);lv_obj_center(l);if(out)*out=l;
 if(cb)addButtonAction(b,cb,LV_EVENT_CLICKED,(void*)id);return b;
}
static void selected(lv_obj_t *o,bool on){lv_obj_set_style_bg_color(o,lv_color_hex(on?0xa87837:0x39454b),0);}
// ADV is a child page of PERF; its tab shows ADV while open, tapping returns to PERF.
static void refreshNavigation(){
 const unsigned tab=visiblePage==10?8:visiblePage;
 for(unsigned i=0;i<10;i++)selected(navBtn[i],i==tab);
 lv_label_set_text(navPerfLabel,visiblePage==10?"ADV":"PERF");
}
static void pageCB(lv_event_t *e){unsigned n=(uintptr_t)lv_event_get_user_data(e);if(n>=11)return;if(n!=visiblePage){++patContext;patPressTarget=nullptr;}if(n==3&&visiblePage!=3){patEditView=false;patSelectStep=false;}visiblePage=n;patternVisible=n==3;dirty=true;for(unsigned i=0;i<11;i++){if(i==n)lv_obj_clear_flag(screenPages[i],LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(screenPages[i],LV_OBJ_FLAG_HIDDEN);}refreshNavigation();}
static void keyCB(lv_event_t *e){MPSettings s=desired;s.keys^=1u<<(uintptr_t)lv_event_get_user_data(e);change(s);}
static void sectionCB(lv_event_t *e){MPSettings s=desired;s.section=(uintptr_t)lv_event_get_user_data(e);change(s);}
static void pageTransport(uint8_t mode){MPSettings s=mpPageTransport(desired,mode,clockStartPending);bool switched=s.mode!=desired.mode;if(change(s)){clockStartPending=false;if(!s.playing||switched)phaseActive=false;}}
static void playCB(lv_event_t *){pageTransport(desired.mode);}
static void panicCB(lv_event_t *){panic();}
static void padCB(lv_event_t *e){recordHit((uintptr_t)lv_event_get_user_data(e),110);}
static void allCB(lv_event_t *){for(unsigned i=0;i<14;i++)trigger(i,127);}
static void sliderCB(lv_event_t *e){if(origRefreshing)return;unsigned id=(uintptr_t)lv_event_get_user_data(e);int v=lv_slider_get_value(lv_event_get_target(e));MPSettings s=desired;switch(id){case 0:s.tempo=v;break;case 1:s.volume=v;break;case 2:s.balance=v;break;case 3:s.qu=v;break;case 4:s.gu=v;break;case 5:s.ta=v;break;}change(s);}
static void resetCB(lv_event_t *){portENTER_CRITICAL(&statsMux);stats=DTPerfStats{};clipped=0;portEXIT_CRITICAL(&statsMux);drops=0;}
static void modeCB(lv_event_t *){setMode(!desired.mode);}
static void varCB(lv_event_t *e){seqEdit({SEQ_VARIATION,uint8_t((uintptr_t)lv_event_get_user_data(e))});}
static void patChooseTrack(unsigned t){if(t<14){editTrack=t;dirty=true;}}
static void patGroupCB(lv_event_t *e){unsigned g=(uintptr_t)lv_event_get_user_data(e);if(g<4)patChooseTrack(MP_GROUP_FIRST[g]);}
static void patRowCB(lv_event_t *e){int t=mpPatTrack(mpPatGroup(editTrack),(uintptr_t)lv_event_get_user_data(e));if(t>=0)patChooseTrack(t);}
static void patTrackCB(lv_event_t *e){patChooseTrack((editTrack+((uintptr_t)lv_event_get_user_data(e)?1:13))%14);}
static void patViewCB(lv_event_t *){patEditView=!patEditView;patSelectStep=false;dirty=true;}
static void patSelectCB(lv_event_t *){patSelectStep=!patSelectStep;if(patSelectStep&&perfStep/16!=editPage)perfStep=editPage*16;dirty=true;}
static void patToggleCell(unsigned t,unsigned st){auto &p=controlStorage->editPattern;if(t>=14||st>=p.length[editVar])return;seqEdit({SEQ_CELL,editVar,uint8_t(t),uint8_t(st),mpPatToggle(p.cell[editVar][t][st],editVel,editAccent)});}
static bool patContextMatches(){return patternVisible&&patShownVar==editVar&&patShownPage==editPage&&patShownTrack==editTrack&&patShownEdit==patEditView&&patShownSelect==patSelectStep;}
static void patCellPressCB(lv_event_t *e){patPressTarget=patContextMatches()?lv_event_get_target(e):nullptr;patPressContext=patContext;}
static bool patCellAccept(lv_event_t *e){bool ok=patContextMatches()&&patPressTarget==lv_event_get_target(e)&&patPressContext==patContext;patPressTarget=nullptr;return ok;}
static void patGridCB(lv_event_t *e){if(!patCellAccept(e))return;unsigned i=(uintptr_t)lv_event_get_user_data(e);int t=mpPatTrack(mpPatGroup(editTrack),i/16);if(t<0)return;unsigned st=mpPatColumn(editPage,i%16);patChooseTrack(t);perfStep=st;patToggleCell(t,st);}
static void stepCB(lv_event_t *e){if(!patCellAccept(e))return;unsigned st=mpPatColumn(editPage,(uintptr_t)lv_event_get_user_data(e));if(st>=controlStorage->editPattern.length[editVar])return;perfStep=st;dirty=true;if(!patSelectStep)patToggleCell(editTrack,st);}
static void lengthCB(lv_event_t *){uint8_t n=controlStorage->editPattern.length[editVar];seqEdit({SEQ_LENGTH,editVar,0,0,uint8_t(n==64?16:n*2)});}
static void chainCB(lv_event_t *){seqEdit({SEQ_CHAIN,0,0,0,uint8_t((controlStorage->editPattern.chain+1)%3)});}
static void swingCB(lv_event_t *){uint8_t x=controlStorage->editPattern.swing;seqEdit({SEQ_SWING,0,0,0,uint8_t(x>=45?0:x>=40?45:x+10)});}
static void bankCB(lv_event_t *e){unsigned n=controlStorage->editPattern.length[editVar]/16;editPage=(editPage+n+((uintptr_t)lv_event_get_user_data(e)?1:n-1))%n;perfStep=editPage*16;dirty=true;}
static bool patSelectedStep(){return patEditView&&patSelectStep;}
static void velCB(lv_event_t *e){if(!patCellAccept(e))return;if(patSelectedStep()){if(!patContextMatches())return;uint8_t x=controlStorage->editPattern.cell[editVar][editTrack][perfStep];if(x)seqEdit({SEQ_CELL,editVar,editTrack,perfStep,mpPatVelocity(x)});}else{editVel=mpPatNextVelocity(editVel);dirty=true;}}
static void accentCB(lv_event_t *e){if(!patCellAccept(e))return;if(patSelectedStep()){if(!patContextMatches())return;uint8_t x=controlStorage->editPattern.cell[editVar][editTrack][perfStep];if(x)seqEdit({SEQ_CELL,editVar,editTrack,perfStep,mpPatAccent(x)});}else{editAccent=!editAccent;dirty=true;}}
static void patPerfCB(lv_event_t *e){if(!patCellAccept(e)||!patSelectedStep()||!patContextMatches())return;uint8_t f=controlStorage->editPattern.perf[editVar][editTrack][perfStep];seqEdit({SEQ_PERF,editVar,editTrack,perfStep,(uintptr_t)lv_event_get_user_data(e)?mpPatRatchet(f):mpPatProbability(f)});}
static void muteCB(lv_event_t *e){if(!patCellAccept(e))return;seqEdit({SEQ_MUTE,0,editTrack,0,uint8_t(!(controlStorage->editPattern.mute&(1u<<editTrack)))});}
static void soloCB(lv_event_t *e){if(!patCellAccept(e))return;seqEdit({SEQ_SOLO,0,editTrack,0,uint8_t(!(controlStorage->editPattern.solo&(1u<<editTrack)))});}
static void clearCB(lv_event_t *e){if(!patCellAccept(e))return;seqEdit({SEQ_CLEAR_TRACK,editVar,editTrack});}
static void tempoCB(lv_event_t *e){MPSettings x=desired;int bpm=int(x.tempo)+((uintptr_t)lv_event_get_user_data(e)?5:-5);x.tempo=bpm<20?20:bpm>300?300:bpm;change(x);}
static void seqPlayCB(lv_event_t *){pageTransport(1);}
static void origPlayCB(lv_event_t *){pageTransport(0);}
static void patVisible(lv_obj_t *o,bool show){if(show)lv_obj_clear_flag(o,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);}
static void patEnabled(lv_obj_t *o,bool enable){if(enable)lv_obj_clear_state(o,LV_STATE_DISABLED);else lv_obj_add_state(o,LV_STATE_DISABLED);}
static void patColor(lv_obj_t *o,uint32_t color){lv_obj_set_style_bg_color(o,lv_color_hex(color),0);}
static constexpr uint32_t patColors[]={0xb5853e,0xb96b43,0x9569b4,0x388b79,0x547da9,0x547da9,0x547da9,0x388b79,0x388b79,0x388b79,0x388b79,0x9569b4,0x9569b4,0x9569b4};
static void patCellRefresh(PatCellUI &u,const MPPattern &p,unsigned t,unsigned st,bool play,bool detail,bool cursor){
 uint8_t x=p.cell[editVar][t][st];bool playable=mpPatPlayable(p,editVar,t,st);bool silent=(p.mute&(1u<<t))||(p.solo&&!(p.solo&(1u<<t)));
 // Cache all inputs that can affect style, including the actual group/track.
 uint32_t key=x|(t<<8)|(st<<12)|(uint32_t(play)<<18)|(uint32_t(playable)<<19)|(uint32_t(silent)<<20)|(uint32_t(cursor)<<21);
 if(u.key==key)return;
 uint32_t prev=u.key;u.key=key;
 uint32_t bg=x?(playable&&!silent?patColors[t]:0x53545b):(playable?(st/4%2?0x344c60:0x23384a):0x20262b);
 if((prev^key)&~((1u<<18)|(1u<<21)))patColor(u.button,bg);
 lv_obj_set_style_border_width(u.button,play||cursor?2:0,0);lv_obj_set_style_border_color(u.button,lv_color_hex(play?0x62e9e7:0xf5df9b),0);
 if((prev^key)&0x3f0ffu){if(detail){if(x)lv_label_set_text_fmt(u.label,"%02u%s\n%u",st+1,(x&128)?"!":"",x&127);else lv_label_set_text_fmt(u.label,"%02u",st+1);}else lv_label_set_text(u.label,(x&128)?"!":"");
 if(u.bar){patVisible(u.bar,x!=0);if(x)lv_obj_set_width(u.bar,2+((x&127)*16+63)/127);}}
}
static void refreshPattern(uint8_t sv,uint8_t ss,uint8_t nv,bool changed){
 if(!patternVisible)return;
 auto &p=controlStorage->editPattern;
 if(editPage>=p.length[editVar]/16)editPage=0;
 if(perfStep/16!=editPage||perfStep>=p.length[editVar])perfStep=editPage*16;
 if(!patContextMatches()){++patContext;patPressTarget=nullptr;patShownVar=editVar;patShownPage=editPage;patShownTrack=editTrack;patShownEdit=patEditView;patShownSelect=patSelectStep;changed=true;}
 const unsigned g=mpPatGroup(editTrack);const bool running=desired.mode&&desired.playing&&ss<64;
 if(changed){
 patVisible(patGrid,!patEditView);patVisible(patEditor,patEditView);lv_label_set_text(patViewLabel,patEditView?"EDIT":"GRID");
 for(unsigned v=0;v<4;v++)selected(varBtn[v],v==editVar);
 lv_label_set_text_fmt(lengthLabel,"LEN %u",p.length[editVar]);lv_label_set_text(chainLabel,p.chain==1?"CHAIN AB":p.chain==2?"CHAIN A-D":"CHAIN OFF");
 for(unsigned k=0;k<2;k++){lv_label_set_text_fmt(patPageLabel[k],"%u-%u",editPage*16+1,editPage*16+16);lv_label_set_text_fmt(patSwingLabel[k],"SW %u",p.swing);lv_label_set_text_fmt(patVelLabel[k],"VEL %u",editVel);selected(patAccentBtn[k],editAccent);patColor(patMuteBtn[k],p.mute&(1u<<editTrack)?0x963e40:0x39454b);patColor(patSoloBtn[k],p.solo&(1u<<editTrack)?0x8054a0:0x39454b);}
 lv_label_set_text(seqPlayLabel,desired.mode?(desired.playing?"STOP":clockStartPending?"CANCEL":"START"):"START");patColor(seqPlayBtn,desired.mode&&(desired.playing||clockStartPending)?0x963e40:0x347862);
 if(patEditView){
 lv_label_set_text_fmt(patTrackLabel,"%s%s%s",MP_VOICE_NAMES[editTrack],p.mute&(1u<<editTrack)?" M":"",p.solo&(1u<<editTrack)?" S":"");lv_label_set_text(patSelectLabel,patSelectStep?"STEP":"DRAW");uint8_t x=p.cell[editVar][editTrack][perfStep],f=p.perf[editVar][editTrack][perfStep];
 if(patSelectStep){if(x)lv_label_set_text_fmt(patVelLabel[1],"VEL %u",x&127);else lv_label_set_text(patVelLabel[1],"VEL --");selected(patAccentBtn[1],x&128);}
 patEnabled(patVelBtn[1],!patSelectStep||x);patEnabled(patAccentBtn[1],!patSelectStep||x);patEnabled(patProbBtn,patSelectStep);patEnabled(patRatBtn,patSelectStep);
 lv_label_set_text_fmt(patProbLabel,"PROB %u",100-10*(f&15));lv_label_set_text_fmt(patRatLabel,"RATCHET %u",1+(f>>4));
 auto l=mpFindLock(p,editVar,editTrack,perfStep);lv_label_set_text_fmt(patDetailLabel,"%s %02u | LEN %u | LOCK %s%s",patSelectStep?"STEP":"LAST",perfStep+1,mpTrackLength(p,editVar,editTrack),l&&l->level!=255?"L":"-",l&&l->pan!=255?"P":"-");
 }else{
 for(unsigned j=0;j<4;j++)selected(patGroupBtn[j],j==g);
 for(unsigned r=0;r<4;r++){int t=mpPatTrack(g,r);patVisible(patRowBtn[r],t>=0);for(auto &u:patGridCell[r])patVisible(u.button,t>=0);if(t<0)continue;lv_label_set_text_fmt(patRowLabel[r],"%s%s%s",MP_VOICE_NAMES[t],p.mute&(1u<<t)?" M":"",p.solo&(1u<<t)?" S":"");patColor(patRowBtn[r],p.mute&(1u<<t)?0x963e40:p.solo&(1u<<t)?0x8054a0:t==editTrack?0xa87837:0x39454b);}
 if(patLastGroup!=g){for(auto &row:patGridCell)for(auto &u:row)u.key=0xffffffffu;patLastGroup=g;}
 }
 }
 // Audible variation marker is independent of the selected edit variation.
 uint8_t audible=running?sv:255;if(changed||audible!=patAudibleVar){for(unsigned v=0;v<4;v++){lv_obj_set_style_border_width(varBtn[v],audible==v?2:0,0);lv_obj_set_style_border_color(varBtn[v],lv_color_hex(0x62e9e7),0);}patAudibleVar=audible;}
 if(running)lv_label_set_text_fmt(runLabel,"%c%02u > %c%s",'A'+sv,ss+1,'A'+nv,uiPatternPending?"*":"");else lv_label_set_text(runLabel,uiPatternPending?"QUEUED":desired.mode&&clockStartPending?"WAIT":"STOP");
 if(patEditView){for(unsigned c=0;c<16;c++){unsigned st=mpPatColumn(editPage,c);patCellRefresh(patEditCell[c],p,editTrack,st,mpPatPlayhead(p,editVar,editTrack,st,sv,ss,running),true,patSelectStep&&perfStep==st);}}
 else{uint8_t master=running&&sv==editVar&&ss/16==editPage?ss%16:255;for(unsigned c=0;c<16;c++){unsigned st=mpPatColumn(editPage,c);if(changed)lv_label_set_text_fmt(patNumber[c],"%02u",st+1);if(changed||c==master||c==patMasterColumn)lv_obj_set_style_text_color(patNumber[c],lv_color_hex(c==master?0x62e9e7:st%4==0?0xe6bd77:0x9eb7c9),0);for(unsigned r=0;r<MP_GROUP_COUNT[g];r++){unsigned t=MP_GROUP_FIRST[g]+r;patCellRefresh(patGridCell[r][c],p,t,st,mpPatPlayhead(p,editVar,t,st,sv,ss,running),false,false);}}patMasterColumn=master;}
}
static void soundSelectCB(lv_event_t *e){soundVoice=(uintptr_t)lv_event_get_user_data(e);midiDesignVoice=soundVoice;dirty=true;}
static void soundSliderCB(lv_event_t *e){if(designRefreshing)return;designChange(soundVoice,(uintptr_t)lv_event_get_user_data(e),lv_slider_get_value(lv_event_get_target(e)));}
static void soundResetCB(lv_event_t *){designReset(soundVoice);}
static void soundResetAllCB(lv_event_t *){designReset(MP_VOICES);}
static void soundAuditionCB(lv_event_t *){if(!desired.mode){MPSettings x=desired;x.mode=1;x.playing=0;if(!change(x))return;}trigger(soundVoice,110);}
static void mixerBankCB(lv_event_t *){mixerBank^=1;dirty=true;}
static void mixerSliderCB(lv_event_t *e){if(designRefreshing)return;unsigned id=(uintptr_t)lv_event_get_user_data(e);designChange(mixerBank*7+id%7,id<7?MP_LEVEL:MP_PAN,lv_slider_get_value(lv_event_get_target(e)));}
static void mixerMaskCB(lv_event_t *e){unsigned id=(uintptr_t)lv_event_get_user_data(e),t=mixerBank*7+id%7;bool solo=id>=7;uint16_t mask=solo?controlStorage->editPattern.solo:controlStorage->editPattern.mute;seqEdit({solo?SEQ_SOLO:SEQ_MUTE,0,uint8_t(t),0,uint8_t(!(mask&(1u<<t)))});}
static void refreshDesign(){
 designRefreshing=true;
 if(visiblePage==4){lv_label_set_text_fmt(soundTrackLabel,"%s | EXT ONLY",MP_VOICE_NAMES[soundVoice]);for(unsigned v=0;v<14;v++)selected(soundSelect[v],v==soundVoice);
 for(unsigned p=0;p<MP_PARAM_COUNT;p++){bool on=mpParamAvailable(soundVoice,p);if(on){lv_obj_clear_state(soundSlider[p],LV_STATE_DISABLED);lv_slider_set_value(soundSlider[p],desiredDesign[soundVoice].p[p],LV_ANIM_OFF);lv_label_set_text_fmt(soundLabel[p],"%s %d",MP_PARAMS[p].name,desiredDesign[soundVoice].p[p]);}else{lv_obj_add_state(soundSlider[p],LV_STATE_DISABLED);lv_slider_set_value(soundSlider[p],MP_PARAMS[p].neutral,LV_ANIM_OFF);lv_label_set_text_fmt(soundLabel[p],"%s --",MP_PARAMS[p].name);}}}
 if(visiblePage==5){lv_label_set_text(mixerBankLabel,mixerBank?"8-14":"1-7");for(unsigned j=0;j<7;j++){unsigned v=mixerBank*7+j;auto &d=desiredDesign[v];lv_label_set_text(mixName[j],MP_VOICE_NAMES[v]);lv_slider_set_value(mixLevel[j],d.p[MP_LEVEL],LV_ANIM_OFF);lv_slider_set_value(mixPan[j],d.p[MP_PAN],LV_ANIM_OFF);lv_label_set_text_fmt(mixValue[j],"%d%%\nP%+d",d.p[MP_LEVEL],d.p[MP_PAN]);selected(mixMute[j],controlStorage->editPattern.mute&(1u<<v));selected(mixSolo[j],controlStorage->editPattern.solo&(1u<<v));}}
 designRefreshing=false;
}
static void createDesignPages(){
 lv_obj_t *p=screenPages[4];for(unsigned v=0;v<14;v++){lv_obj_t *l;soundSelect[v]=buttonAt(p,MP_VOICE_NAMES[v],4+(v%7)*68,1+(v/7)*24,65,22,soundSelectCB,v,&l);lv_obj_set_style_text_font(l,&lv_font_montserrat_12,0);}
 soundTrackLabel=labelAt(p,"BD | EXT ONLY",5,50);lv_obj_set_style_text_font(soundTrackLabel,&lv_font_montserrat_12,0);
 for(unsigned i=0;i<MP_PARAM_COUNT;i++){int x=5+(i%4)*119,y=68+(i/4)*37;soundLabel[i]=labelAt(p,"",x,y);lv_obj_set_style_text_font(soundLabel[i],&lv_font_montserrat_12,0);soundSlider[i]=lv_slider_create(p);lv_obj_set_pos(soundSlider[i],x+9,y+19);lv_obj_set_size(soundSlider[i],98,7);lv_slider_set_range(soundSlider[i],MP_PARAMS[i].lo,MP_PARAMS[i].hi);lv_obj_set_style_bg_color(soundSlider[i],lv_color_hex(0xc39556),LV_PART_INDICATOR);lv_obj_add_event_cb(soundSlider[i],soundSliderCB,LV_EVENT_VALUE_CHANGED,(void*)(uintptr_t)i);}
 buttonAt(p,"EXT AUD",4,181,125,30,soundAuditionCB,0);buttonAt(p,"ORIG RESET",133,181,164,30,soundResetCB,0);lv_obj_t *all=buttonAt(p,"HOLD RESET ALL",301,181,175,30,nullptr,0);addButtonAction(all,soundResetAllCB,LV_EVENT_LONG_PRESSED,nullptr);
 p=screenPages[5];buttonAt(p,"1-7",4,1,80,25,mixerBankCB,0,&mixerBankLabel);labelAt(p,"EXT MIXER | LEVEL / PAN",98,6);
 for(unsigned j=0;j<7;j++){int x=4+j*68;mixName[j]=labelAt(p,"",x+15,31);mixLevel[j]=lv_slider_create(p);lv_obj_set_pos(mixLevel[j],x+26,51);lv_obj_set_size(mixLevel[j],10,69);lv_slider_set_range(mixLevel[j],0,150);lv_obj_set_style_bg_color(mixLevel[j],lv_color_hex(0xc39556),LV_PART_INDICATOR);lv_obj_add_event_cb(mixLevel[j],mixerSliderCB,LV_EVENT_VALUE_CHANGED,(void*)(uintptr_t)j);
 mixValue[j]=labelAt(p,"",x+10,126);lv_obj_set_style_text_font(mixValue[j],&lv_font_montserrat_12,0);
 mixPan[j]=lv_slider_create(p);lv_obj_set_pos(mixPan[j],x+9,159);lv_obj_set_size(mixPan[j],47,7);lv_slider_set_range(mixPan[j],-100,100);lv_obj_set_style_bg_color(mixPan[j],lv_color_hex(0xc39556),LV_PART_INDICATOR);lv_obj_add_event_cb(mixPan[j],mixerSliderCB,LV_EVENT_VALUE_CHANGED,(void*)(uintptr_t)(j+7));
 mixMute[j]=buttonAt(p,"M",x,181,30,30,mixerMaskCB,j);mixSolo[j]=buttonAt(p,"S",x+33,181,30,30,mixerMaskCB,j+7);}
}
// Called exclusively on control core (or setup before the tasks start).
static void captureProject(){controlStorage->currentProject.fx=desiredFX;controlStorage->currentProject.settings=desired;controlStorage->currentProject.settings.playing=0;controlStorage->currentProject.pattern=controlStorage->editPattern;controlStorage->currentProject.song=desiredSong;controlStorage->currentProject.variation=editVar;memcpy(controlStorage->currentProject.design,desiredDesign,sizeof(desiredDesign));mpName(controlStorage->currentProject,libraryName);}
// Only Core 0 calls these. No transport, project, MIDI or GUI changes.
static void auditStart(){
 if(!rtalSerialDebug)return;
 if(benchBusy()||auditActive){MP_DEBUG_PRINTLN("AUDIT REJECT | bench or audit already active");return;}
 auditDrops=auditIO=auditIOErrors=auditIOMax=auditNameIO=auditNameErrors=auditNameMax=0;
 portENTER_CRITICAL(&statsMux);
 auditWindow=MPAuditWindow{};auditStartUs=esp_timer_get_time();
 auditTxBase=__atomic_load_n(&txDrops,__ATOMIC_RELAXED);auditKitBase=__atomic_load_n(&kitApplied,__ATOMIC_ACQUIRE);auditPatternBase=__atomic_load_n(&patternApplied,__ATOMIC_ACQUIRE);auditPerformanceBase=__atomic_load_n(&performanceApplied,__ATOMIC_ACQUIRE);auditSongBase=__atomic_load_n(&songApplied,__ATOMIC_ACQUIRE);auditActive=true;
 portEXIT_CRITICAL(&statsMux);
 MP_DEBUG_PRINTLN("AUDIT BEGIN | live GUI MIDI SD | debug 0 optional; debug 1 before audit stop");
}
static void auditStop(){
 if(!rtalSerialDebug)return;
 if(!auditActive){MP_DEBUG_PRINTLN("AUDIT REJECT | no active window");return;}
 MPAuditWindow w;uint64_t elapsed;uint32_t tx,kit,pattern,performance,song;
 portENTER_CRITICAL(&statsMux);auditActive=false;w=auditWindow;elapsed=esp_timer_get_time()-auditStartUs;
 tx=__atomic_load_n(&txDrops,__ATOMIC_RELAXED)-auditTxBase;kit=__atomic_load_n(&kitApplied,__ATOMIC_ACQUIRE)-auditKitBase;pattern=__atomic_load_n(&patternApplied,__ATOMIC_ACQUIRE)-auditPatternBase;performance=__atomic_load_n(&performanceApplied,__ATOMIC_ACQUIRE)-auditPerformanceBase;song=__atomic_load_n(&songApplied,__ATOMIC_ACQUIRE)-auditSongBase;
 portEXIT_CRITICAL(&statsMux);
 const auto &t=w.timing;
 MP_DEBUG_PRINTF("AUDIT RESULT | blocks=%u elapsed_us=%llu budget_us=%u dsp_avg=%u dsp_max=%u pre_avg=%u pre_max=%u total_max=%u write_max=%u over90=%u misses=%u tx_errors=%u driver_errors=%u short=%u clips=%u drops=%u midi_tx_drops=%u\n",t.blocks,(unsigned long long)elapsed,BUDGET,t.dspAvg(),t.dspMax,t.workAvg(),t.workMax,t.totalMax,w.writeMax,w.over90,t.misses,t.xruns,w.driverErrors,w.shortWrites,w.clips,auditDrops,tx);
 MP_DEBUG_PRINTF("AUDIT COVERAGE | orig=%u ext=%u playing=%u ext_playing=%u all_fx_playing=%u active_union=0x%04X kit_applied=%u pattern_applied=%u perf_applied=%u song_applied=%u lib_io=%u lib_io_errors=%u lib_io_max_us=%u name_io=%u name_errors=%u name_max_us=%u delay_ram=%u\n",w.origBlocks,w.extBlocks,w.playingBlocks,w.extPlayingBlocks,w.allFxPlayingBlocks,w.activeUnion,kit,pattern,performance,song,auditIO,auditIOErrors,auditIOMax,auditNameIO,auditNameErrors,auditNameMax,synth.fx.delayBuffer!=nullptr);
 MP_DEBUG_PRINTF("AUDIT STACK | audio=%u control=%u library=%u\n",unsigned(uxTaskGetStackHighWaterMark(audioHandle)),unsigned(uxTaskGetStackHighWaterMark(nullptr)),unsigned(uxTaskGetStackHighWaterMark(libraryHandle)));
 memoryReport("AUDIT_END");
}
static void benchStart(unsigned seconds){
 if(auditActive){MP_DEBUG_PRINTLN("BENCH REJECT | audit stop first");return;}
 if(benchBusy()||libraryBusy()||desired.playing||clockStartPending||recallBusy()||uxQueueMessagesWaiting(commands)){MP_DEBUG_PRINTLN("BENCH REJECT | STOP and wait for command queue/recall");return;}
 captureProject();if(!mpPrepareProject(controlStorage->currentProject,recallMailbox)){MP_DEBUG_PRINTLN("BENCH REJECT | invalid project");return;}
 benchBlocks=mpBenchBlocks(seconds);__atomic_store_n(&benchAbort,0,__ATOMIC_RELAXED);__atomic_store_n(&benchReady,0,__ATOMIC_RELAXED);
 MP_DEBUG_PRINTF("BENCH BEGIN | cases=%u warm_blocks=%u blocks=%u budget_us=%u delay=%u gui=paused midi=discard sd=none\n",MP_BENCH_CASES,MP_BENCH_WARM,benchBlocks,BUDGET,synth.fx.delayBuffer!=nullptr);memoryReport("BENCH_BEGIN");
 __atomic_store_n(&benchState,1,__ATOMIC_RELEASE);
}
static void benchService(){
 if(__atomic_load_n(&benchReady,__ATOMIC_ACQUIRE)){
  const auto &r=benchReport;const auto &w=r.window;const auto &t=w.timing;
  MP_DEBUG_PRINTF("BENCH RESULT | id=%u name=\"%s\" blocks=%u elapsed_us=%llu dsp_avg=%u dsp_max=%u pre_avg=%u pre_max=%u total_max=%u write_max=%u over70=%u over90=%u misses=%u tx_errors=%u driver_errors=%u short=%u clips=%u rails=%u peak=%u active_max=%u active_union=0x%04X warm_miss=%u warm_tx=%u delay=%u audio_stack_hwm=%u control_stack_hwm=%u\n",r.id,mpBenchName(r.id),t.blocks,(unsigned long long)r.elapsedUs,t.dspAvg(),t.dspMax,t.workAvg(),t.workMax,t.totalMax,w.writeMax,w.over70,w.over90,t.misses,t.xruns,w.txFail,w.shortWrite,w.clip,w.rails,w.peak,w.activeMax,w.activeUnion,r.warmMiss,r.warmTX,r.delay,r.stack,unsigned(uxTaskGetStackHighWaterMark(nullptr)));
  memoryReport("BENCH_CASE");__atomic_store_n(&benchReady,0,__ATOMIC_RELEASE);
 }
 if(__atomic_load_n(&benchState,__ATOMIC_ACQUIRE)==2&&!__atomic_load_n(&benchReady,__ATOMIC_ACQUIRE)){MP_DEBUG_PRINTF("BENCH END | aborted=%u restored=1 transport=STOP\n",__atomic_load_n(&benchAbort,__ATOMIC_RELAXED)!=0);memoryReport("BENCH_END");midiClock.reset();clockStartPending=phaseActive=false;Board::suppressTouchUntilReleased();dirty=true;__atomic_store_n(&benchState,0,__ATOMIC_RELEASE);}
}
static bool recallProject(const MPProject &p){if(desired.playing||clockStartPending||recallBusy())return false;if(!mpPrepareProject(p,recallMailbox))return false;__atomic_store_n(&recallPending,true,__ATOMIC_RELEASE);MPCommand c{};c.type=MP_RECALL;if(!enqueue(c)){__atomic_store_n(&recallPending,false,__ATOMIC_RELEASE);return false;}desiredFX=p.fx;desired=p.settings;controlStorage->editPattern=p.pattern;desiredSong=p.song;workflow.project();editVar=p.variation;editPage=0;perfStep=0;++patContext;patPressTarget=nullptr;memcpy(desiredDesign,p.design,sizeof(desiredDesign));dirty=true;return true;}
static void libMsg(const char *t){snprintf(libMessage,sizeof(libMessage),"%s",t);MP_DEBUG_PRINTF("LIB %s\n",t);dirty=true;}
static bool recallKit(const MPProject &p){
 if(recallBusy()||!mpPrepareProject(p,recallMailbox))return false;
 __atomic_store_n(&recallPending,true,__ATOMIC_RELEASE);MPCommand c{};c.type=MP_RECALL_KIT;
 if(!enqueue(c)){__atomic_store_n(&recallPending,false,__ATOMIC_RELEASE);return false;}
 mpKitSettings(desired,p.settings);desiredFX=p.fx;
 controlStorage->editPattern.mute=p.pattern.mute;controlStorage->editPattern.solo=p.pattern.solo;
 memcpy(desiredDesign,p.design,sizeof(desiredDesign));dirty=true;return true;
}
static bool recallPattern(const MPProject &p){
 if(recallBusy()||!mpProjectValid(p))return false;
 recallMailbox.project=p; // no voice preparation needed
 __atomic_store_n(&patternRejected,false,__ATOMIC_RELAXED);
 __atomic_store_n(&recallPending,true,__ATOMIC_RELEASE);MPCommand c{};c.type=MP_RECALL_PATTERN;
 if(!enqueue(c)){__atomic_store_n(&recallPending,false,__ATOMIC_RELEASE);return false;}
 uiPatternPending=true;dirty=true;return true;
}
static bool recallPerformance(const MPProject &p,bool song=false){
 if(recallBusy()||!mpPrepareProject(p,recallMailbox))return false;
 __atomic_store_n(&patternRejected,false,__ATOMIC_RELAXED);
 __atomic_store_n(&recallPending,true,__ATOMIC_RELEASE);MPCommand c{};c.type=song?MP_RECALL_SONG:MP_RECALL_PERFORMANCE;
 if(!enqueue(c)){__atomic_store_n(&recallPending,false,__ATOMIC_RELEASE);return false;}
 uiPatternPending=true;dirty=true;return true;
}
static bool libraryRequest(LibraryOp op,MPRecordKind k,unsigned slot,bool wasLive=false){
 if(k>MP_SONG||slot>127)return false;
 if(!mpLibraryAllowed(k,op==LIB_SAVE,op==LIB_CHECK,desired.playing||clockStartPending,desired.mode)){libMsg("STOP FIRST");return false;}
 // Do not lose a GUI LOAD or MIDI PC just because a background name read is in flight.
 if(libraryBusy()||recallBusy()){
  if(libraryBusy()&&!recallBusy()&&libraryJob.op==LIB_NAME&&!deferredLibrary&&op!=LIB_SAVE){deferredLibraryJob={op,k,slot,MPStore::INVALID};deferredLibraryJob.liveQuantized=op==LIB_LOAD&&k!=MP_KIT&&(desired.playing||clockStartPending);deferredLibrary=true;libMsg(op==LIB_CHECK?"WAIT NAME / CHECK QUEUED":"WAIT NAME / LOAD QUEUED");return true;}
  libMsg("LIBRARY BUSY / RETRY");return false;
 }
 if(op==LIB_SAVE){
  if(!nameEdited&&controlStorage->names.entries[k][slot].status==255){libMsg("WAIT FOR SLOT NAME / RETRY");return false;}
  captureProject();auto &p=controlStorage->currentProject;
  if(!mpName(p,libraryName)){libMsg("INVALID NAME");return false;}
  if(k==MP_SONG){p.song.enabled=1;p.settings.mode=1;}
  controlStorage->loadedProject=p; // snapshot at request; captureProject serializes playing=0
  saveRevision=workflow.revision[k];
 }
 libraryJob={op,k,slot,MPStore::INVALID};libraryJob.liveQuantized=op==LIB_LOAD&&(k==MP_PATTERN||k==MP_PERFORMANCE||k==MP_SONG)&&(wasLive||desired.playing||clockStartPending);
 __atomic_store_n(&libraryState,1,__ATOMIC_RELEASE);xTaskNotifyGive(libraryHandle);
 libMsg(op==LIB_SAVE?"SAVING...":op==LIB_CHECK?"CHECKING...":"LOADING...");return true;
}
static bool libraryLoad(MPRecordKind k,unsigned slot){return libraryRequest(LIB_LOAD,k,slot);}
static void librarySave(){libraryRequest(LIB_SAVE,libraryKind,librarySlot[libraryKind]);}
static void libraryPreview(){libraryRequest(LIB_CHECK,libraryKind,librarySlot[libraryKind]);}
static void libraryService(){
 if(uiRecallPending&&!__atomic_load_n(&recallPending,__ATOMIC_ACQUIRE)){
  if(uiRecallKind==MP_KIT){loadedKitSlot=uiRecallSlot;memcpy(loadedKitName,uiRecallName,24);MP_DEBUG_PRINTF("KIT APPLIED | count=%u\n",__atomic_load_n(&kitApplied,__ATOMIC_ACQUIRE));libMsg("KIT APPLIED");}
  else if(uiRecallKind==MP_PATTERN){
   if(uiPatternPending&&__atomic_load_n(&patternRejected,__ATOMIC_ACQUIRE))libMsg("PATTERN REJECTED / RETRY");else {
   if(uiPatternPending){++patContext;patPressTarget=nullptr;auto &p=recallMailbox.project;auto &dst=controlStorage->editPattern;uint16_t mute=dst.mute,solo=dst.solo;dst=p.pattern;dst.mute=mute;dst.solo=solo;editVar=p.variation;editPage=0;perfStep=0;workflow.clean(MP_PATTERN);if(desired.tempo!=p.settings.tempo)workflow.pattern();workflow.project();MP_DEBUG_PRINTF("PATTERN APPLIED | count=%u slot=%u\n",__atomic_load_n(&patternApplied,__ATOMIC_ACQUIRE),uiRecallSlot);}
   libMsg("PATTERN APPLIED");}
  }else if(uiPerformancePending()){
   if(__atomic_load_n(&patternRejected,__ATOMIC_ACQUIRE))libMsg("PROJECT REJECTED / RETRY");else{
    const auto &p=recallMailbox.project;
    mpKitSettings(desired,p.settings);desiredFX=p.fx;memcpy(desiredDesign,p.design,sizeof(desiredDesign));
    controlStorage->editPattern=p.pattern;editVar=p.variation;editPage=0;perfStep=0;++patContext;patPressTarget=nullptr;
    if(uiRecallKind==MP_SONG){desiredSong=p.song;desiredSong.enabled=1;songCursor=0;editVar=desiredSong.entry[0].var;}
    loadedKitSlot=-1;snprintf(loadedKitName,sizeof loadedKitName,"%c%03u EMBEDDED","PBFS"[uiRecallKind],uiRecallSlot);
    workflow.clean(MP_KIT);workflow.clean(MP_PATTERN);if(desired.tempo!=p.settings.tempo)workflow.pattern();
    // Live scope intentionally retains song/tempo/mode/original rhythm. A full
    // project is not necessarily identical to the file, so mark it modified.
    workflow.project();MP_DEBUG_PRINTF("%s APPLIED | count=%u slot=%u\n",uiRecallKind==MP_SONG?"SONG":"PERF",uiRecallKind==MP_SONG?__atomic_load_n(&songApplied,__ATOMIC_ACQUIRE):__atomic_load_n(&performanceApplied,__ATOMIC_ACQUIRE),uiRecallSlot);
    char msg[40];snprintf(msg,sizeof msg,"%s %c%03u APPLIED",uiRecallKind==MP_SONG?"SONG":"PERF","PBFS"[uiRecallKind],uiRecallSlot);libMsg(msg);
   }
  }else{loadedKitSlot=-1;memcpy(loadedKitName,"EMBEDDED",9);libMsg("PROJECT APPLIED");}
  if(!uiPatternPending||!__atomic_load_n(&patternRejected,__ATOMIC_ACQUIRE)){
   if(uiRecallKind==MP_SONG||uiRecallKind==MP_PERFORMANCE){loadedSlot[MP_KIT]=loadedSlot[MP_PATTERN]=-1;if(uiRecallKind==MP_SONG||!uiPatternPending){loadedSlot[MP_SONG]=loadedSlot[MP_PERFORMANCE]=-1;}}
   loadedSlot[uiRecallKind]=uiRecallSlot;memcpy(loadedName[uiRecallKind],uiRecallName,24);
  }
  uiPatternPending=uiRecallPending=false;dirty=true;
 }
 if(__atomic_load_n(&libraryState,__ATOMIC_ACQUIRE)!=2)return;
 const auto j=libraryJob;const auto &p=controlStorage->loadedProject;
 if(j.op==LIB_NAME){
  controlStorage->names.put(j.kind,j.slot,j.result,p);if(libraryKind==j.kind&&librarySlot[j.kind]==j.slot)syncBrowseName();
  if(auditActive){++auditNameIO;if(j.result==MPStore::INVALID||j.result==MPStore::IO_ERROR||j.result==MPStore::NO_SD)++auditNameErrors;if(j.elapsedUs>auditNameMax)auditNameMax=j.elapsedUs;}
  __atomic_store_n(&libraryState,0,__ATOMIC_RELEASE);dirty=true;
  if(deferredLibrary){auto next=deferredLibraryJob;deferredLibrary=false;libraryRequest(next.op,next.kind,next.slot,next.liveQuantized);}
  return;
 }
 if(j.op!=LIB_SAVE||j.result==MPStore::OK){controlStorage->names.put(j.kind,j.slot,j.result,p);if(libraryKind==j.kind&&librarySlot[j.kind]==j.slot)syncBrowseName();}
 if(auditActive){++auditIO;if(j.result!=MPStore::OK&&j.result!=MPStore::FACTORY&&j.result!=MPStore::BACKUP)++auditIOErrors;if(j.elapsedUs>auditIOMax)auditIOMax=j.elapsedUs;}
 MP_DEBUG_PRINTF("LIB IO | op=%u kind=%u slot=%u result=%u elapsed_us=%u stack_hwm=%u\n",unsigned(j.op),unsigned(j.kind),j.slot,unsigned(j.result),j.elapsedUs,j.stack);
 if(j.op==LIB_SAVE){if(j.result==MPStore::OK){workflow.saved(j.kind,saveRevision);if(libraryKind==j.kind&&librarySlot[j.kind]==j.slot)syncBrowseName();}libMsg(MPStore::message(j.result));}
 else if(j.result!=MPStore::OK&&j.result!=MPStore::FACTORY&&j.result!=MPStore::BACKUP){libMsg(MPStore::message(j.result));}
 else if(j.op==LIB_CHECK){ // don't overwrite name of a different browsed slot
  if(libraryKind==j.kind&&librarySlot[j.kind]==j.slot){syncBrowseName();libMsg(MPStore::message(j.result));}
  else libMsg("CHECK DONE / SLOT CHANGED");
 }else if(!mpLibraryAllowed(j.kind,false,false,desired.playing||clockStartPending,desired.mode)){libMsg("LOAD CANCELED / STOP FIRST");}
 else {
  bool ok=false;
  if(j.kind==MP_KIT)ok=recallKit(p);
  else if(j.kind==MP_PATTERN&&(j.liveQuantized||desired.playing||clockStartPending))ok=recallPattern(p);
  else if((j.kind==MP_PERFORMANCE||j.kind==MP_SONG)&&(j.liveQuantized||desired.playing||clockStartPending))ok=recallPerformance(p,j.kind==MP_SONG);
  else {captureProject();controlStorage->mergedProject=mpMerge(controlStorage->currentProject,p,j.kind);ok=recallProject(controlStorage->mergedProject);}
  if(ok){uiRecallPending=true;uiRecallKind=j.kind;uiRecallSlot=j.slot;memcpy(uiRecallName,p.name,24);
   if(j.kind==MP_KIT){workflow.clean(MP_KIT);workflow.project();}else if(j.kind==MP_PATTERN){if(!uiPatternPending){workflow.clean(MP_PATTERN);workflow.project();}}else if(!uiPatternPending)workflow.cleanAll();
   if(libraryKind==j.kind&&librarySlot[j.kind]==j.slot){nameEdited=false;syncBrowseName();}
   if(j.kind==MP_KIT){char msg[64];snprintf(msg,sizeof(msg),"KIT QUEUED / %s",MPStore::message(j.result));libMsg(msg);}else if(uiPatternPending)libMsg(j.kind==MP_SONG?"SONG QUEUED / NEXT LOOP":j.kind==MP_PERFORMANCE?"PERF QUEUED / NEXT LOOP":"PATTERN QUEUED / NEXT LOOP");else libMsg(MPStore::message(j.result));
  }else libMsg("RECALL FAILED / RETRY");
 }
 __atomic_store_n(&libraryState,0,__ATOMIC_RELEASE);
}
static void libKindCB(lv_event_t *){libraryKind=MPRecordKind((libraryKind+1)%4);browseChanged();libMsg("BROWSE / LOAD / HOLD SAVE");}
static void libSlotStep(int d){librarySlot[libraryKind]=(librarySlot[libraryKind]+128+d)%128;browseChanged();snprintf(libMessage,sizeof libMessage,"BROWSE / LOAD / HOLD SAVE");dirty=true;}
static void libSlotCB(lv_event_t *e){libSlotStep(int((uintptr_t)lv_event_get_user_data(e))-10);}
static MPBrowseHold browseHold;
static void libRepeatCB(lv_event_t *e){auto *b=lv_event_get_target(e);auto code=lv_event_get_code(e);
 if(code==LV_EVENT_PRESSED||code==LV_EVENT_RELEASED||code==LV_EVENT_PRESS_LOST){browseHold.reset();return;}
 int16_t x,y;lv_area_t a;lv_obj_get_coords(b,&a);
 if(visiblePage!=6||!Board::touchHeldForRepeat()||!Board::touchPosition(x,y)||x<a.x1||x>a.x2||y<a.y1||y>a.y2){browseHold.reset();return;}
 if(code==LV_EVENT_LONG_PRESSED){if(!browseHold.begin((uintptr_t)b,Board::touchLastChangeMs(),Board::acceptTouchAction()))return;}
 else if(!browseHold.again((uintptr_t)b,Board::touchLastChangeMs(),true))return;
 libSlotStep(int((uintptr_t)lv_event_get_user_data(e))-10);
}
static void libBrowseButton(lv_obj_t *p,const char *label,int x,int w,uintptr_t id){auto *b=buttonAt(p,label,x,2,w,30,libSlotCB,id);
 for(auto code:{LV_EVENT_PRESSED,LV_EVENT_RELEASED,LV_EVENT_PRESS_LOST,LV_EVENT_LONG_PRESSED,LV_EVENT_LONG_PRESSED_REPEAT})lv_obj_add_event_cb(b,libRepeatCB,code,(void*)id);
}
static void libLoadCB(lv_event_t *){libraryLoad(libraryKind,librarySlot[libraryKind]);}
static void libSaveCB(lv_event_t *){librarySave();}
static void libPreviewCB(lv_event_t *){libraryPreview();}
static void namePosCB(lv_event_t *e){int d=(uintptr_t)lv_event_get_user_data(e)?1:-1;int n=int(strlen(libraryName));nameCursor=(nameCursor+24+d)%24;if(nameCursor>n)nameCursor=n<23?n:22;if(nameCursor>22)nameCursor=22;dirty=true;}
static void nameCharCB(lv_event_t *e){if(uiPerformancePending())return;nameEdited=true;const char *alphabet=" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";int d=(uintptr_t)lv_event_get_user_data(e)?1:-1,n=strlen(alphabet);char *pos=libraryName+nameCursor;const char *f=*pos?strchr(alphabet,*pos):nullptr;int idx=f?int(f-alphabet):0;*pos=alphabet[(idx+n+d)%n];workflow.mark(libraryKind);dirty=true;}
static void nameDelCB(lv_event_t *){if(uiPerformancePending())return;nameEdited=true;if(nameCursor==0){memcpy(libraryName,"NEW",4);memset(libraryName+4,0,20);}else {memset(libraryName+nameCursor,0,24-nameCursor);--nameCursor;}workflow.mark(libraryKind);dirty=true;}
static void songEdit(lv_event_t *e){if(desired.playing||clockStartPending){libMsg("STOP FIRST");return;}unsigned op=(uintptr_t)lv_event_get_user_data(e);captureProject();auto &s=controlStorage->currentProject.song;if(songCursor>=s.count)songCursor=s.count-1;auto &entry=s.entry[songCursor];if(op==0)s.enabled=!s.enabled;else if(op==1){songCursor=(songCursor+s.count-1)%s.count;dirty=true;return;}else if(op==2){songCursor=(songCursor+1)%s.count;dirty=true;return;}else if(op==3)entry.var=(entry.var+1)%4;else if(op==4)entry.repeats=entry.repeats==16?1:entry.repeats+1;else if(op==5&&s.count<16){s.entry[s.count]={0,1};songCursor=s.count++;}else if(op==6&&s.count>1){for(unsigned i=songCursor;i+1<s.count;i++)s.entry[i]=s.entry[i+1];s.entry[--s.count]={0,1};if(songCursor>=s.count)songCursor=s.count-1;}if(!recallProject(controlStorage->currentProject))libMsg("SONG EDIT BUSY");else libMsg("SONG UPDATED / LOOP");}
static void songPlayCB(lv_event_t *){if(desired.playing||clockStartPending){playCB(nullptr);return;}captureProject();controlStorage->currentProject.song.enabled=1;controlStorage->currentProject.settings.mode=1;if(recallProject(controlStorage->currentProject)){MPSettings x=desired;x.playing=1;change(x);}else libMsg("RECALL BUSY");}
// Symmetric, fixed-width slot navigator. The read-only display never consumes touch actions.
static void createLibraryBrowser(lv_obj_t *p){
 buttonAt(p,"KIT",4,2,112,30,libKindCB,0,&libKindLabel);
 libBrowseButton(p,"-10",124,62,0);
 libBrowseButton(p,"-",190,58,9);
 auto *slot=lv_obj_create(p);lv_obj_remove_style_all(slot);lv_obj_set_pos(slot,252,2);lv_obj_set_size(slot,94,30);
 lv_obj_set_style_bg_opa(slot,LV_OPA_COVER,0);lv_obj_set_style_bg_color(slot,lv_color_hex(0x202c32),0);
 lv_obj_set_style_border_width(slot,1,0);lv_obj_set_style_border_color(slot,lv_color_hex(0xa87837),0);lv_obj_set_style_radius(slot,4,0);
 lv_obj_clear_flag(slot,LV_OBJ_FLAG_CLICKABLE);lv_obj_clear_flag(slot,LV_OBJ_FLAG_SCROLLABLE);
 libSlotLabel=lv_label_create(slot);lv_label_set_text(libSlotLabel,"P008");lv_obj_set_width(libSlotLabel,90);
 lv_obj_set_style_text_font(libSlotLabel,&lv_font_montserrat_16,0);lv_obj_set_style_text_color(libSlotLabel,lv_color_hex(0xf5df9b),0);
 lv_obj_set_style_text_align(libSlotLabel,LV_TEXT_ALIGN_CENTER,0);lv_obj_clear_flag(libSlotLabel,LV_OBJ_FLAG_CLICKABLE);lv_obj_center(libSlotLabel);
 libBrowseButton(p,"+",350,58,11);
 libBrowseButton(p,"+10",412,62,20);
}
static void createLibraryPages(){lv_obj_t *p=screenPages[6];createLibraryBrowser(p);libNameLabel=labelAt(p,"",8,43);buttonAt(p,"CHECK",4,67,140,34,libPreviewCB,0);buttonAt(p,"LOAD",149,67,140,34,libLoadCB,0);lv_obj_t *save=buttonAt(p,"HOLD SAVE",294,67,180,34,nullptr,0);addButtonAction(save,libSaveCB,LV_EVENT_LONG_PRESSED,nullptr);
 libEditLabel=labelAt(p,"SAVE NAME",8,111);lv_obj_set_style_text_font(libEditLabel,&lv_font_montserrat_12,0);buttonAt(p,"POS <",4,133,91,31,namePosCB,0);buttonAt(p,"POS >",100,133,91,31,namePosCB,1);buttonAt(p,"CHAR -",196,133,91,31,nameCharCB,0);buttonAt(p,"CHAR +",292,133,91,31,nameCharCB,1);buttonAt(p,"TRUNC",388,133,86,31,nameDelCB,0);loadedKitLabel=labelAt(p,"KIT DEFAULT",8,169);lv_obj_set_style_text_font(loadedKitLabel,&lv_font_montserrat_12,0);libStatus=labelAt(p,"",8,191);lv_obj_set_style_text_font(libStatus,&lv_font_montserrat_12,0);
 p=screenPages[7];songInfo=labelAt(p,"",8,5);songEntry=labelAt(p,"",8,34);buttonAt(p,"SONG OFF",4,67,120,31,songEdit,0,&songEnableLabel);buttonAt(p,"< ENTRY",128,67,110,31,songEdit,1);buttonAt(p,"ENTRY >",242,67,110,31,songEdit,2);buttonAt(p,"VAR",356,67,118,31,songEdit,3);buttonAt(p,"REPEAT +",4,105,150,33,songEdit,4);buttonAt(p,"ADD",159,105,150,33,songEdit,5);buttonAt(p,"REMOVE",314,105,160,33,songEdit,6);songPlayBtn=buttonAt(p,"START",4,152,225,38,songPlayCB,0,&songPlayLabel);buttonAt(p,"PANIC",234,152,240,38,panicCB,0);songStatus=labelAt(p,"Loop / A-D variations / edit stopped",8,196);}
static void refreshLibrary(){const char *k[]={"KIT","PATTERN","PERF","SONG"};lv_label_set_text_fmt(libKindLabel,"%s%s",k[libraryKind],workflow.unsaved[libraryKind]?" *":"");lv_label_set_text_fmt(libSlotLabel,"%c%03u","PBFS"[libraryKind],librarySlot[libraryKind]);lv_label_set_text_fmt(libNameLabel,"SELECTED: %s",controlStorage->names.display(libraryKind,librarySlot[libraryKind]));lv_label_set_text_fmt(libEditLabel,"SAVE NAME: %s [%u:%c]",libraryName,nameCursor+1,libraryName[nameCursor]?libraryName[nameCursor]:'_');if(loadedSlot[libraryKind]>=0)lv_label_set_text_fmt(loadedKitLabel,"LOADED: %c%03d %s%s","PBFS"[libraryKind],loadedSlot[libraryKind],loadedName[libraryKind],workflow.unsaved[libraryKind]?" *":"");else lv_label_set_text_fmt(loadedKitLabel,"LOADED: %s",libraryKind==MP_KIT?loadedKitName:"--");if(uiPatternPending)lv_label_set_text_fmt(libStatus,"%c%03u QUEUED / NEXT LOOP / EDIT LOCK","PBFS"[uiRecallKind],uiRecallSlot);else lv_label_set_text(libStatus,libMessage);}
static void refreshSong(){if(songCursor>=desiredSong.count)songCursor=desiredSong.count-1;uint8_t pos,rep;portENTER_CRITICAL(&statsMux);pos=heardSongPos;rep=heardSongRepeat;portEXIT_CRITICAL(&statsMux);if(desired.playing&&desired.mode&&desiredSong.enabled)lv_label_set_text_fmt(songInfo,"SONG ON | %u entries | PLAY %u/%u",desiredSong.count,pos+1,rep+1);else lv_label_set_text_fmt(songInfo,"SONG %s | %u entries | STOP",desiredSong.enabled?"ON":"OFF",desiredSong.count);auto e=desiredSong.entry[songCursor];lv_label_set_text_fmt(songEntry,"ENTRY %u/%u  |  VAR %c  |  REPEAT %u",songCursor+1,desiredSong.count,'A'+e.var,e.repeats);lv_label_set_text(songEnableLabel,desiredSong.enabled?"SONG ON":"SONG OFF");lv_label_set_text(songStatus,libMessage);selected(songPlayBtn,desired.playing||clockStartPending);lv_label_set_text(songPlayLabel,desired.playing?"STOP":clockStartPending?"CANCEL":"START");}
static bool phaseSend(uint32_t us,uint8_t index=0){MPCommand c{};c.type=MP_PHASE;c.tickUs=us;c.voice=index;return enqueue(c);}
static void clockMode(bool ext){if(desired.playing)return;extClock=ext;midiClock.reset();clockStartPending=false;phaseActive=false;phaseSend(0);dirty=true;}
static void clockService(){if(!extClock)return;if(phaseActive&&!midiClock.locked(micros())){if(phaseSend(0))phaseActive=false;}if(clockStartPending&&midiClock.source.owner&&uint32_t(micros()-midiClock.source.last)>=600000u){clockStartPending=false;dirty=true;}}
static void learnIO(bool save){if(libraryBusy()){lv_label_set_text(advLearnStatus,"LIBRARY BUSY");return;}if(desired.playing||clockStartPending){lv_label_set_text(advLearnStatus,"STOP FIRST");return;}unsigned conflicts=0;bool ok=controlStorage->store.ready&&(save?MPLearnStore::save(midiLearn):MPLearnStore::load(midiLearn,&conflicts));if(ok&&!save&&conflicts)MP_DEBUG_PRINTF("LEARN MAP CONFLICTS SKIPPED | count=%u\n",conflicts);lv_label_set_text(advLearnStatus,ok?(save?"MAP SAVED":"MAP LOADED"):"MAP I/O / NO VALID FILE");MP_DEBUG_PRINTF("LEARN %s %s\n",save?"SAVE":"LOAD",ok?"OK":"FAIL");if(ok&&!save)learnArmed=false;dirty=true;}
static void advCB(lv_event_t *e){unsigned op=(uintptr_t)lv_event_get_user_data(e);unsigned len=controlStorage->editPattern.length[editVar];if(perfStep>=len)perfStep=0;unsigned n=controlStorage->editPattern.trackLength[editVar][editTrack];switch(op){case 0:seqEdit({SEQ_TRACK_LENGTH,editVar,editTrack,0,uint8_t(n==0?64:n-1)});break;case 1:seqEdit({SEQ_TRACK_LENGTH,editVar,editTrack,0,uint8_t(n==64?0:n+1)});break;case 2:seqEdit({SEQ_LOCK_LEVEL,editVar,editTrack,perfStep,255});break;case 3:seqEdit({SEQ_LOCK_PAN,editVar,editTrack,perfStep,255});break;case 4:learnIO(true);break;case 5:learnIO(false);break;case 6:editTrack=(editTrack+1)%14;break;case 7:perfStep=(perfStep+len-1)%len;break;case 8:perfStep=(perfStep+1)%len;break;}dirty=true;}
static void advSliderCB(lv_event_t *e){if(advRefreshing)return;unsigned p=(uintptr_t)lv_event_get_user_data(e);unsigned val=lv_slider_get_value(lv_event_get_target(e));seqEdit({p?SEQ_LOCK_PAN:SEQ_LOCK_LEVEL,editVar,editTrack,perfStep,uint8_t(val)});dirty=true;}
static void createAdvancedPage(){auto *p=screenPages[10];advInfo=labelAt(p,"",5,1);advLength=labelAt(p,"",5,24);buttonAt(p,"LEN -",205,22,82,27,advCB,0);buttonAt(p,"LEN +",291,22,82,27,advCB,1);buttonAt(p,"TRACK",377,22,99,27,advCB,6);buttonAt(p,"STEP -",4,54,94,27,advCB,7);buttonAt(p,"STEP +",102,54,94,27,advCB,8);
 for(unsigned i=0;i<2;i++){int x=4+i*240;advLockLabel[i]=labelAt(p,"",x,87);advLockSlider[i]=lv_slider_create(p);lv_obj_set_pos(advLockSlider[i],x+9,112);lv_obj_set_size(advLockSlider[i],144,8);lv_slider_set_range(advLockSlider[i],0,i?200:150);lv_obj_add_event_cb(advLockSlider[i],advSliderCB,LV_EVENT_VALUE_CHANGED,(void*)(uintptr_t)i);buttonAt(p,"OFF",x+162,99,70,30,advCB,2+i);}buttonAt(p,"SAVE MAP",4,143,150,30,advCB,4);buttonAt(p,"LOAD MAP",159,143,150,30,advCB,5);buttonAt(p,"BACK PERF",314,143,162,30,pageCB,8);advLearnStatus=labelAt(p,"MAP: explicit save / STOP",5,182);}
static void refreshAdvanced(){if(visiblePage!=10)return;unsigned len=controlStorage->editPattern.length[editVar];if(perfStep>=len)perfStep=0;auto l=mpFindLock(controlStorage->editPattern,editVar,editTrack,perfStep);unsigned used=0;for(auto k:controlStorage->editPattern.locks)if(k.v!=255)++used;lv_label_set_text_fmt(advInfo,"V%c %s STEP %u | LOCKS %u/64",'A'+editVar,MP_VOICE_NAMES[editTrack],perfStep+1,used);unsigned n=controlStorage->editPattern.trackLength[editVar][editTrack];if(n)lv_label_set_text_fmt(advLength,"LEN %u (eff %u)",n,mpTrackLength(controlStorage->editPattern,editVar,editTrack));else lv_label_set_text_fmt(advLength,"LEN FOLLOW %u",len);advRefreshing=true;for(unsigned i=0;i<2;i++){unsigned val=l?(i?l->pan:l->level):255;if(val==255)lv_label_set_text_fmt(advLockLabel[i],"%s OFF",i?"PAN":"LEVEL");else lv_label_set_text_fmt(advLockLabel[i],"%s %d",i?"PAN":"LEVEL",i?int(val)-100:int(val));lv_slider_set_value(advLockSlider[i],val==255?(i?100:100):val,LV_ANIM_OFF);}advRefreshing=false;}

static void setTx(bool on){if(on&&desired.playing&&!txEnable)return;txEnable=on;__atomic_store_n(&txAudioEnabled,on,__ATOMIC_RELAXED);dirty=true;}
static void perfCB(lv_event_t *e){unsigned op=(uintptr_t)lv_event_get_user_data(e);unsigned len=controlStorage->editPattern.length[editVar];if(perfStep>=len)perfStep=0;uint8_t f=controlStorage->editPattern.perf[editVar][editTrack][perfStep];
 switch(op){case 0:clockMode(!extClock);break;case 1:recordArm=!recordArm;break;case 2:setTx(!txEnable);break;case 3:seqEdit({SEQ_VARIATION,uint8_t((editVar+1)%4)});perfStep=0;break;case 4:editTrack=(editTrack+1)%14;break;case 5:perfStep=(perfStep+len-1)%len;break;case 6:perfStep=(perfStep+1)%len;break;case 7:seqEdit({SEQ_PERF,editVar,editTrack,perfStep,uint8_t((f&0xf0)|((f&15)==10?0:(f&15)+1))});break;case 8:seqEdit({SEQ_PERF,editVar,editTrack,perfStep,uint8_t((f&15)|(((f>>4)+1)%4<<4))});break;case 9:learnParam=(learnParam+1)%10;break;case 10:learnVoice=(learnVoice+1)%14;break;case 11:learnArmed=mpParamAvailable(learnVoice,learnParam)&&!learnArmed;break;case 12:midiLearn=MPLearn{};learnArmed=false;break;}dirty=true;}
static void fxParam(unsigned id,int value){MPFXSettings s=desiredFX;switch(id){case 0:s.delay=value;break;case 1:s.time=value;break;case 2:s.feedback=value;break;case 3:s.phaser=value;break;case 4:s.rate=value;break;case 5:s.reverb=value;break;default:return;}fxChange(s);}
static void fxCB(lv_event_t *e){if(!fxRefreshing)fxParam((uintptr_t)lv_event_get_user_data(e),lv_slider_get_value(lv_event_get_target(e)));}
static void fxModeCB(lv_event_t *){if(!desired.mode)setMode(1);}
static void fxResetCB(lv_event_t *){MPFXSettings s=desiredFX;s.delay=s.phaser=s.reverb=0;fxChange(s);}
static void createPerformancePages(){lv_obj_t *p=screenPages[8];perfClockLabel=labelAt(p,"",5,2);perfInfo=labelAt(p,"",5,67);
 const char *top[]={"CLOCK I/E","REC ARM","MIDI TX"};for(unsigned i=0;i<3;i++)buttonAt(p,top[i],4+i*159,28,154,29,perfCB,i);
 const char *edit[]={"VAR","TRACK","STEP -","STEP +","PROB","RATCHET"};for(unsigned i=0;i<6;i++)buttonAt(p,edit[i],4+i*79,94,76,29,perfCB,3+i);
 const char *learn[]={"PARAM","VOICE","LEARN","CLEAR MAP"};for(unsigned i=0;i<4;i++)buttonAt(p,learn[i],4+i*119,147,115,29,perfCB,9+i);buttonAt(p,"ADV: TRACK LENGTH / LOCKS / MAP",4,181,472,30,pageCB,10);
 p=screenPages[9];const char *names[]={"DELAY","TIME ms","FEEDBACK","PHASER","RATE","REVERB"};for(unsigned i=0;i<6;i++){int x=6+(i%3)*158,y=10+(i/3)*63;fxLabel[i]=labelAt(p,names[i],x,y);fxSlider[i]=lv_slider_create(p);lv_obj_set_pos(fxSlider[i],x+5,y+25);lv_obj_set_size(fxSlider[i],136,8);lv_slider_set_range(fxSlider[i],i==1?20:0,i==1?500:i==2?85:100);lv_obj_add_event_cb(fxSlider[i],fxCB,LV_EVENT_VALUE_CHANGED,(void*)(uintptr_t)i);}buttonAt(p,"BYPASS ALL",4,151,154,35,fxResetCB,0);fxModeBtn=buttonAt(p,"USE EXT (STOP)",166,151,154,35,fxModeCB,0);fxStatusLabel=labelAt(p,"",5,194);lv_obj_set_style_text_font(fxStatusLabel,&lv_font_montserrat_12,0);}
static void refreshPerformance(){if(visiblePage==8){unsigned len=controlStorage->editPattern.length[editVar];if(perfStep>=len)perfStep=0;unsigned f=controlStorage->editPattern.perf[editVar][editTrack][perfStep];lv_label_set_text_fmt(perfClockLabel,"CLK %s %s | REC %s | TX %s",extClock?"EXT":"INT",extClock?(midiClock.locked(micros())?"TEMPO":"WAIT"):"",recordArm?"ON":"OFF",txEnable?"ON":"OFF");lv_label_set_text_fmt(perfInfo,"V%c %s %u | P%u%% R%u | L:%s %s %s",'A'+editVar,MP_VOICE_NAMES[editTrack],perfStep+1,100-10*(f&15),1+(f>>4),MP_VOICE_NAMES[learnVoice],MP_PARAMS[learnParam].name,learnArmed?"ARM":"");}if(visiblePage==9){fxRefreshing=true;unsigned vals[]={desiredFX.delay,desiredFX.time,desiredFX.feedback,desiredFX.phaser,desiredFX.rate,desiredFX.reverb};const char *names[]={"DELAY","TIME ms","FEEDBACK","PHASER","RATE","REVERB"};for(unsigned i=0;i<6;i++){lv_slider_set_value(fxSlider[i],vals[i],LV_ANIM_OFF);lv_label_set_text_fmt(fxLabel[i],"%s %u",names[i],vals[i]);}fxRefreshing=false;
 const bool ram=synth.fx.delayBuffer!=nullptr;
 const bool wet=(desiredFX.delay&&ram)||desiredFX.phaser||desiredFX.reverb;
 if(desired.mode)lv_obj_add_flag(fxModeBtn,LV_OBJ_FLAG_HIDDEN);else lv_obj_clear_flag(fxModeBtn,LV_OBJ_FLAG_HIDDEN);
 lv_label_set_text_fmt(fxStatusLabel,"%s | %s",!desired.mode?"ORIG: FX BYPASSED":wet?"EXT: FX ACTIVE":"EXT: FX OFF",ram?"DELAY RAM OK":"NO DELAY RAM");
 lv_obj_set_style_text_color(fxStatusLabel,lv_color_hex(!desired.mode?0xc39556:wet?0x83c7a2:0xf0e3c9),0);
 }}
static lv_obj_t *patPanel(lv_obj_t *p){auto *o=lv_obj_create(p);lv_obj_remove_style_all(o);lv_obj_set_pos(o,0,29);lv_obj_set_size(o,480,184);lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);lv_obj_clear_flag(o,LV_OBJ_FLAG_CLICKABLE);return o;}
static lv_obj_t *patButton(lv_obj_t *p,const char *s,int x,int y,int w,int h,lv_event_cb_t cb,uintptr_t id,lv_obj_t **out=nullptr){lv_obj_t *l;auto *b=buttonAt(p,s,x,y,w,h,cb,id,&l);lv_obj_set_style_text_font(l,&lv_font_montserrat_12,0);lv_obj_set_style_shadow_width(b,0,0);lv_obj_set_style_border_width(b,0,0);if(out)*out=l;return b;}
static void patBank(lv_obj_t *p,unsigned k,int x,int y){patButton(p,"<",x,y,29,25,bankCB,0);patPageLabel[k]=labelAt(p,"1-16",x+33,y+5);lv_obj_set_style_text_font(patPageLabel[k],&lv_font_montserrat_12,0);patButton(p,">",x+87,y,29,25,bankCB,1);}
static void patControls(lv_obj_t *p,unsigned k,int y){patVelBtn[k]=patButton(p,"VEL 110",4,y,77,27,velCB,0,&patVelLabel[k]);patAccentBtn[k]=patButton(p,"ACCENT",84,y,78,27,accentCB,0);patMuteBtn[k]=patButton(p,"MUTE",165,y,65,27,muteCB,0);patSoloBtn[k]=patButton(p,"SOLO",233,y,62,27,soloCB,0);patButton(p,"SW 0",298,y,69,27,swingCB,0,&patSwingLabel[k]);for(auto *b:{patVelBtn[k],patAccentBtn[k],patMuteBtn[k],patSoloBtn[k]})lv_obj_add_event_cb(b,patCellPressCB,LV_EVENT_PRESSED,nullptr);}
static void createPatternPage(lv_obj_t *p){
 const char *vn[]={"A","B","C","D"};for(unsigned v=0;v<4;v++)varBtn[v]=patButton(p,vn[v],4+v*30,1,27,26,varCB,v);
 patButton(p,"LEN 16",126,1,60,26,lengthCB,0,&lengthLabel);patButton(p,"CHAIN OFF",189,1,83,26,chainCB,0,&chainLabel);runLabel=labelAt(p,"STOP",276,8);lv_obj_set_style_text_font(runLabel,&lv_font_montserrat_12,0);lv_obj_set_style_text_color(runLabel,lv_color_hex(0x62e9e7),0);
 patButton(p,"GRID",351,1,49,26,patViewCB,0,&patViewLabel);seqPlayBtn=patButton(p,"START",403,1,73,26,seqPlayCB,0,&seqPlayLabel);
 patGrid=patPanel(p);patEditor=patPanel(p);patVisible(patEditor,false);
 for(unsigned c=0;c<16;c++){auto *l=patNumber[c]=labelAt(patGrid,"",63+c*26,0);lv_obj_set_style_text_font(l,&lv_font_montserrat_12,0);}
 for(unsigned r=0;r<4;r++){patRowBtn[r]=patButton(patGrid,"",4,14+r*27,53,25,patRowCB,r,&patRowLabel[r]);for(unsigned c=0;c<16;c++){auto q=mpPatGridRect(r,c);auto &u=patGridCell[r][c];u.button=patButton(patGrid,"",q.x,q.y,q.w,q.h,patGridCB,r*16+c,&u.label);lv_obj_add_event_cb(u.button,patCellPressCB,LV_EVENT_PRESSED,nullptr);lv_obj_set_style_radius(u.button,2,0);lv_obj_align(u.label,LV_ALIGN_TOP_MID,0,1);u.bar=lv_obj_create(u.button);lv_obj_remove_style_all(u.bar);lv_obj_set_size(u.bar,10,3);lv_obj_align(u.bar,LV_ALIGN_BOTTOM_LEFT,3,-3);lv_obj_set_style_bg_opa(u.bar,LV_OPA_COVER,0);lv_obj_set_style_bg_color(u.bar,lv_color_hex(0xf0e3c9),0);lv_obj_clear_flag(u.bar,LV_OBJ_FLAG_CLICKABLE);lv_obj_clear_flag(u.bar,LV_OBJ_FLAG_SCROLLABLE);patVisible(u.bar,false);}}
 const char *groups[]={"DRUMS","METAL","LATIN","PERC"};for(unsigned g=0;g<4;g++)patGroupBtn[g]=patButton(patGrid,groups[g],4+g*84,123,81,25,patGroupCB,g);patBank(patGrid,0,360,123);patControls(patGrid,0,153);patButton(patGrid,"EDIT >",370,153,106,27,patViewCB,0);
 patButton(patEditor,"<",4,0,31,25,patTrackCB,0);patTrackLabel=labelAt(patEditor,"BD",42,5);patButton(patEditor,">",138,0,31,25,patTrackCB,1);patBank(patEditor,1,181,0);patButton(patEditor,"DRAW",311,0,82,25,patSelectCB,0,&patSelectLabel);patButton(patEditor,"ADV",397,0,79,25,pageCB,10);
 for(unsigned c=0;c<16;c++){auto q=mpPatEditRect(c);auto &u=patEditCell[c];u.button=patButton(patEditor,"",q.x,q.y,q.w,q.h,stepCB,c,&u.label);lv_obj_add_event_cb(u.button,patCellPressCB,LV_EVENT_PRESSED,nullptr);lv_obj_set_style_text_align(u.label,LV_TEXT_ALIGN_CENTER,0);u.bar=nullptr;}
 patControls(patEditor,1,108);auto *clear=patButton(patEditor,"HOLD CLR",370,108,106,27,nullptr,0);lv_obj_add_event_cb(clear,patCellPressCB,LV_EVENT_PRESSED,nullptr);addButtonAction(clear,clearCB,LV_EVENT_LONG_PRESSED,nullptr);
 patProbBtn=patButton(patEditor,"PROB 100",4,139,92,25,patPerfCB,0,&patProbLabel);patRatBtn=patButton(patEditor,"RATCHET 1",99,139,101,25,patPerfCB,1,&patRatLabel);lv_obj_add_event_cb(patProbBtn,patCellPressCB,LV_EVENT_PRESSED,nullptr);lv_obj_add_event_cb(patRatBtn,patCellPressCB,LV_EVENT_PRESSED,nullptr);patButton(patEditor,"BPM-",205,139,73,25,tempoCB,0);patButton(patEditor,"BPM+",282,139,73,25,tempoCB,1);patButton(patEditor,"GRID >",359,139,117,25,patViewCB,0);
 patDetailLabel=labelAt(patEditor,"",5,168);lv_obj_set_style_text_font(patDetailLabel,&lv_font_montserrat_12,0);
}
static void guiBegin(){
 lv_obj_t *root=lv_scr_act();lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_bg_color(root,lv_color_hex(0x171e22),0);lv_obj_set_style_text_color(root,lv_color_hex(0xf0e3c9),0);lv_obj_set_style_text_font(root,&lv_font_montserrat_14,0);
 lv_obj_t *brand=labelAt(root,"RealTimeAudioLab POPS-14",8,4);lv_obj_set_style_text_font(brand,&lv_font_montserrat_12,0);modeBtn=buttonAt(root,"ORIG",252,1,69,22,modeCB,0,&modeLabel);statusLabel=labelAt(root,"120 BPM",332,4);
 const char *pages[]={"ORIG","PAD","SYS","PAT","SND","MIX","LIB","SONG","PERF","EFX"};for(unsigned i=0;i<10;i++){lv_obj_t *l;navBtn[i]=buttonAt(root,pages[i],1+i*48,25,46,28,pageCB,i,&l);if(i==8)navPerfLabel=l;lv_obj_set_style_text_font(l,&lv_font_montserrat_12,0);}
 for(unsigned i=0;i<11;i++){lv_obj_t *p=lv_obj_create(root);screenPages[i]=p;lv_obj_remove_style_all(p);lv_obj_set_pos(p,0,56);lv_obj_set_size(p,480,216);lv_obj_clear_flag(p,LV_OBJ_FLAG_SCROLLABLE);if(i)lv_obj_add_flag(p,LV_OBJ_FLAG_HIDDEN);}
 lv_obj_t *p=screenPages[0];for(unsigned i=0;i<10;i++){keyBtn[i]=buttonAt(p,"",8+(i%5)*94,3+(i/5)*35,90,31,keyCB,i,&keyLabel[i]);lv_obj_set_style_text_font(keyLabel[i],&lv_font_montserrat_12,0);}
 for(unsigned i=0;i<6;i++){int x=10+(i%3)*157,y=78+(i/3)*46;sliderLabel[i]=labelAt(p,"",x,y);sliders[i]=lv_slider_create(p);lv_obj_set_pos(sliders[i],x+5,y+22);lv_obj_set_size(sliders[i],136,8);lv_slider_set_range(sliders[i],i?0:20,i?100:300);lv_obj_set_style_bg_color(sliders[i],lv_color_hex(0xc39556),LV_PART_INDICATOR);lv_obj_add_event_cb(sliders[i],sliderCB,LV_EVENT_VALUE_CHANGED,(void*)(uintptr_t)i);}
 sectionBtn[0]=buttonAt(p,"A",8,179,50,31,sectionCB,0);sectionBtn[1]=buttonAt(p,"B",62,179,50,31,sectionCB,1);playBtn=buttonAt(p,"START",120,179,140,31,origPlayCB,0,&playLabel);buttonAt(p,"PANIC",270,179,105,31,panicCB,0);buttonAt(p,"ALL",383,179,89,31,allCB,0);
 p=screenPages[1];labelAt(p,"14 instruments / MIDI notes",8,4);for(unsigned i=0;i<14;i++){char b[20];snprintf(b,sizeof(b),"%s / %u",MP_VOICE_NAMES[i],MP_NOTES[i]);padBtn[i]=buttonAt(p,b,8+(i%5)*94,27+(i/5)*43,90,38,padCB,i);}buttonAt(p,"ALL 14",8,165,150,40,allCB,0);buttonAt(p,"PANIC",165,165,150,40,panicCB,0);buttonAt(p,"START / STOP",322,165,150,40,playCB,0);
 p=screenPages[2];sysLabel=labelAt(p,"",9,3);buttonAt(p,"RESET STATS",8,174,150,33,resetCB,0);buttonAt(p,"PANIC",166,174,150,33,panicCB,0);buttonAt(p,"ALL 14",324,174,148,33,allCB,0);
 createPatternPage(screenPages[3]);
 createDesignPages();createLibraryPages();createPerformancePages();createAdvancedPage();refreshNavigation();
}
static bool midiSend(uint8_t st,uint8_t a=0,uint8_t b=0){bool ok=true;unsigned n=st>=0xf8?1:3;uint8_t bytes[]={st,a,b};if(Serial1.availableForWrite()>=int(n)){if(Serial1.write(bytes,n)!=n)ok=false;}else ok=false;
#if MP_USB
 if(usbReady&&USB){midiEventPacket_t p={uint8_t(st>=0xf8?15:st>>4),st,a,b};if(!usbMidi.writePacket(&p))ok=false;}
#endif
 if(!ok)__atomic_add_fetch(&txDrops,1,__ATOMIC_RELAXED);return ok;
}
static void serviceTx(){uint32_t now=micros();bool run=txEnable&&desired.playing&&!extClock;if(run!=txRunning){midiSend(run?0xfa:0xfc);txRunning=run;nextClock=now;}if(run&&int32_t(now-nextClock)>=0){midiSend(0xf8);uint32_t dt=2500000u/desired.tempo;nextClock+=dt;if(int32_t(now-nextClock)>=0)nextClock=now+dt;}
 for(unsigned v=0;v<14;v++)if(txActive[v]&&(!txEnable||!desired.playing||int32_t(now-txDue[v])>=0)){if(midiSend(0x89,MP_NOTES[v],0))txActive[v]=false;}
 MPTxHit h;for(unsigned i=0;i<64&&xQueueReceive(txHits,&h,0)==pdTRUE;i++){if(!txEnable||!desired.playing||!desired.mode)continue;if(txActive[h.v]&&!midiSend(0x89,MP_NOTES[h.v],0))continue;midiSend(0x99,MP_NOTES[h.v],h.vel);txActive[h.v]=true;txDue[h.v]=now+30000;}}
static void midiSound(unsigned voice,unsigned param,uint8_t b){auto &info=MP_PARAMS[param];int value=info.lo+(int(b)*(info.hi-info.lo)+63)/127;if(param==MP_PAN)value=b<=64?-100+(int(b)*100+32)/64:((int(b)-64)*100+31)/63;designChange(voice,param,value);}
static void dispatchMidi(uint8_t src,uint8_t s,uint8_t a,uint8_t b){if(benchBusy())return;if(s>=0xf8){if(extClock){if(s!=0xf8&&s!=0xfa&&s!=0xfc)return;uint8_t old=midiClock.source.owner;bool stale=old&&uint32_t(micros()-midiClock.source.last)>=600000u;if(!midiClock.accept(src,s,micros()))return;if(stale||old!=midiClock.source.owner){phaseSend(0);phaseActive=false;if(clockStartPending)dirty=true;clockStartPending=false;}
 if(s==0xfa){MPSettings x=desired;x.playing=0;if(change(x)){clockStartPending=true;phaseActive=false;}return;}
 if(s==0xfc){clockStartPending=false;phaseActive=false;MPSettings x=desired;x.playing=0;change(x);return;}
 if(s==0xf8){MPSettings x=desired;if(midiClock.bpm)x.tempo=midiClock.bpm;if(clockStartPending)x.playing=1;if(x.tempo!=desired.tempo||x.playing!=desired.playing){if(!change(x))return;}clockStartPending=false;if(desired.mode&&desired.playing&&midiClock.tickUs){if(phaseSend(midiClock.tickUs,midiClock.phase))phaseActive=true;}return;}}
 if(s==0xfa||s==0xfc){MPSettings x=desired;x.playing=s==0xfa;change(x);}return;}if((s&0xf0)==0x90&&b){int v=mpNoteVoice(a);if(v>=0)recordHit(v,b);return;}
 if((s&0xf0)==0xc0){int k=midiInput.recordKind(src);if(k>=0)libraryLoad(MPRecordKind(k),a);return;}
 if((s&0xf0)!=0xb0)return;
 if(mpLearnCC(a)){unsigned v,p;if(learnArmed){if(midiLearn.bind(a,learnVoice,learnParam)){learnArmed=false;dirty=true;MP_DEBUG_PRINTF("LEARN BOUND | cc=%u voice=%u param=%u\n",a,learnVoice,learnParam);}else{MP_DEBUG_PRINTLN("LEARN CONFLICT / CLEAR MAP OR USE FREE CC");return;}}if(midiLearn.get(a,v,p)){midiSound(v,p,b);return;}}
 int param=mpSoundCC(a);if(param>=0){midiSound(midiDesignVoice,param,b);return;}
 int fx=mpFXCC(a);if(fx>=0){fxParam(fx,mpFXValue(fx,b));return;}
 MPSettings x=desired;uint8_t pct=(b*100u+63)/127;
 switch(a){
 case CC_VOLUME:x.volume=pct;break;
 case CC_BALANCE:x.balance=pct;break;
 case CC_QUIJADA:x.qu=pct;break;
 case CC_GUIRO:x.gu=pct;break;
 case CC_TAMBOURINE:x.ta=pct;break;
 case CC_TEMPO:x.tempo=20+(b*280u+63)/127;break;
 case CC_SECTION:x.section=b>=64;break;
 case CC_VOICE:midiDesignVoice=mpMidiVoice(b);soundVoice=editTrack=midiDesignVoice;mixerBank=midiDesignVoice/7;dirty=true;return;
 case CC_VARIATION:if(b<4)seqEdit({SEQ_VARIATION,b});return;
 case CC_SWING:seqEdit({SEQ_SWING,0,0,0,uint8_t((b*45u+63)/127)});return;
 case CC_CHAIN:seqEdit({SEQ_CHAIN,0,0,0,uint8_t(b<43?0:b<86?1:2)});return;
 case CC_MUTE:case CC_SOLO:if(midiInput.rise(src,a,b)){unsigned v=midiDesignVoice;bool mute=a==CC_MUTE;uint16_t mask=mute?controlStorage->editPattern.mute:controlStorage->editPattern.solo;seqEdit({mute?SEQ_MUTE:SEQ_SOLO,0,uint8_t(v),0,uint8_t(!(mask&(1u<<v)))});}return;
 case CC_BANK:if(!midiInput.selectBank(src,b))MP_DEBUG_PRINTLN("MIDI BANK IGNORED / USE 0..2");return;
 case CC_PANIC:panic();return;
 case CC_TRANSPORT:if(b>=64){if(!extClock&&!desired.playing){x.playing=1;change(x);}return;} // fall through
 case CC_STOP_TAILS:x.playing=0;if(change(x)){clockStartPending=false;phaseActive=false;phaseSend(0);}return;
 default:return;
 }change(x);}

static void pollMidi(){static DTDinParser din;for(unsigned i=0;i<64&&Serial1.available();i++)din.feed(Serial1.read(),[](uint8_t s,uint8_t a,uint8_t b){dispatchMidi(1,s,a,b);});
#if MP_USB
 midiEventPacket_t p{};if(usbReady&&USB)for(unsigned i=0;i<64&&usbMidi.readPacket(&p);i++)dtUsbDecode(p.header,p.byte1,p.byte2,p.byte3,[](uint8_t s,uint8_t a,uint8_t b){dispatchMidi(2,s,a,b);});
#endif
}
static void console(){static char b[80];static unsigned n=0;static bool overflow=false;for(unsigned i=0;i<64&&Serial.available();i++){char c=Serial.read();if(c=='\r'||c=='\n'){if(n&&!overflow){b[n]=0;int a=0,v=0,t=0,k=0;MPSettings s=desired;if(!strcmp(b,"debug 1")){rtalSerialDebug=true;MP_DEBUG_PRINTLN("DEBUG ON");}else if(!strcmp(b,"debug 0")){rtalSerialDebug=false;}else if(!strcmp(b,"audit start"))auditStart();else if(!strcmp(b,"audit stop"))auditStop();else if(benchBusy()){if(!strcmp(b,"bench abort")||!strcmp(b,"panic")||!strcmp(b,"stop"))__atomic_store_n(&benchAbort,1,__ATOMIC_RELEASE);else MP_DEBUG_PRINTLN("BENCH BUSY | bench abort");}else if(sscanf(b,"bench %d",&a)==1&&a>=2&&a<=60)benchStart(unsigned(a));else if(!strcmp(b,"mem"))memoryReport("MANUAL");else if(!strcmp(b,"touch"))Board::reportTouchStats();else if(!strcmp(b,"touch reset")){Board::resetTouchStats();Board::reportTouchStats();}else if(!strcmp(b,"play")){s.playing=1;change(s);}else if(!strcmp(b,"stop")){clockStartPending=false;s.playing=0;change(s);}else if(!strcmp(b,"panic"))panic();else if(!strcmp(b,"all"))allCB(nullptr);else if(!strcmp(b,"reset"))resetCB(nullptr);else if(!strcmp(b,"mode original"))setMode(0);else if(!strcmp(b,"mode extended"))setMode(1);
else if(sscanf(b,"fx %d %d",&a,&v)==2&&a>=0&&a<6&&v>=0&&v<=(a==1?500:a==2?85:100)&&(a!=1||v>=20))fxParam(a,v);
else if(!strcmp(b,"fx bypass"))fxResetCB(nullptr);
else if(!strcmp(b,"clock external"))clockMode(true);else if(!strcmp(b,"clock internal"))clockMode(false);
else if(sscanf(b,"record %d",&a)==1&&(a==0||a==1)){recordArm=a;dirty=true;}
else if(sscanf(b,"tx %d",&a)==1&&(a==0||a==1))setTx(a);
else if(sscanf(b,"learn %d %d",&t,&a)==2&&t>=0&&t<14&&a>=0&&a<10&&mpParamAvailable(t,a)){learnVoice=t;learnParam=a;learnArmed=true;dirty=true;}
else if(!strcmp(b,"learn save"))learnIO(true);
else if(!strcmp(b,"learn load"))learnIO(false);
else if(sscanf(b,"tracklen %d %d %d",&a,&t,&v)==3&&a>=0&&a<4&&t>=0&&t<14&&v>=0&&v<=64)seqEdit({SEQ_TRACK_LENGTH,uint8_t(a),uint8_t(t),0,uint8_t(v)});
else if(sscanf(b,"locklevel %d %d %d %d",&a,&t,&k,&v)==4&&a>=0&&a<4&&t>=0&&t<14&&k>=0&&k<64&&(v==-1||(v>=0&&v<=150)))seqEdit({SEQ_LOCK_LEVEL,uint8_t(a),uint8_t(t),uint8_t(k),uint8_t(v==-1?255:v)});
else if(sscanf(b,"lockpan %d %d %d %d",&a,&t,&k,&v)==4&&a>=0&&a<4&&t>=0&&t<14&&k>=0&&k<64&&(v==999||(v>=-100&&v<=100)))seqEdit({SEQ_LOCK_PAN,uint8_t(a),uint8_t(t),uint8_t(k),uint8_t(v==999?255:v+100)});
else if(!strcmp(b,"learn clear")){midiLearn=MPLearn{};learnArmed=false;dirty=true;}
else if(sscanf(b,"perf %d %d %d %d",&a,&t,&k,&v)==4&&a>=0&&a<4&&t>=0&&t<14&&k>=0&&k<64&&v>=0&&v<=58)seqEdit({SEQ_PERF,uint8_t(a),uint8_t(t),uint8_t(k),uint8_t(v)});
else if(sscanf(b,"check %d %d",&a,&v)==2&&a>=0&&a<4&&v>=0&&v<128){libraryKind=MPRecordKind(a);librarySlot[a]=v;browseChanged();libraryPreview();}
else if(sscanf(b,"load %d %d",&a,&v)==2&&a>=0&&a<4&&v>=0&&v<128)libraryLoad(MPRecordKind(a),v);
else if(sscanf(b,"save %d %d",&a,&v)==2&&a>=0&&a<4&&v>=0&&v<128){libraryKind=MPRecordKind(a);librarySlot[a]=v;if(!nameEdited)browseChanged();librarySave();}
else if(!strncmp(b,"name ",5)){if(!uiPerformancePending()){captureProject();if(mpName(controlStorage->currentProject,b+5)){memcpy(libraryName,controlStorage->currentProject.name,24);nameEdited=true;nameCursor=0;workflow.mark(libraryKind);dirty=true;}else libMsg("INVALID NAME");}}
else if(sscanf(b,"song %d %d %d",&a,&t,&v)==3&&a>=0&&a<16&&t>=0&&t<4&&v>=1&&v<=16&&!desired.playing){captureProject();if(a>=controlStorage->currentProject.song.count)controlStorage->currentProject.song.count=a+1;controlStorage->currentProject.song.entry[a]={uint8_t(t),uint8_t(v)};if(!recallProject(controlStorage->currentProject))libMsg("SONG EDIT BUSY");else libMsg("SONG UPDATED / LOOP");}
else if(sscanf(b,"song count %d",&a)==1&&a>=1&&a<=16&&!desired.playing){captureProject();controlStorage->currentProject.song.count=a;if(!recallProject(controlStorage->currentProject))libMsg("SONG EDIT BUSY");else libMsg("SONG UPDATED / LOOP");}
else if(sscanf(b,"song enable %d",&a)==1&&a>=0&&a<=1&&!desired.playing){captureProject();controlStorage->currentProject.song.enabled=a;if(!recallProject(controlStorage->currentProject))libMsg("SONG EDIT BUSY");else libMsg("SONG UPDATED / LOOP");}
else if(!strcmp(b,"song play"))songPlayCB(nullptr);
else if(!strcmp(b,"sd retry")){if(libraryBusy())libMsg("LIBRARY BUSY");else if(desired.playing||clockStartPending)libMsg("STOP FIRST");else {controlStorage->names.invalidate();browseChanged();libMsg(controlStorage->store.begin(Board::retrySD(8000000))?"SD READY":"NO SD");}}
else if(sscanf(b,"sound %d %d %d",&t,&a,&v)==3&&t>=0&&t<14&&a>=0&&a<MP_PARAM_COUNT)designChange(t,a,v);
else if(!strcmp(b,"sound reset all"))designReset(MP_VOICES);
else if(sscanf(b,"sound reset %d",&t)==1&&t>=0&&t<14)designReset(t);
else if(!strcmp(b,"sound list")){for(unsigned i=0;i<14;i++){MP_DEBUG_PRINTF("%u %s",i,MP_VOICE_NAMES[i]);for(unsigned p=0;p<MP_PARAM_COUNT;p++)if(mpParamAvailable(i,p))MP_DEBUG_PRINTF(" %s=%d",MP_PARAMS[p].name,desiredDesign[i].p[p]);MP_DEBUG_PRINTLN();}}
else if(sscanf(b,"var %d",&a)==1&&a>=0&&a<4)seqEdit({SEQ_VARIATION,uint8_t(a)});
else if(sscanf(b,"cell %d %d %d %d",&a,&t,&k,&v)==4&&a>=0&&a<4&&t>=0&&t<14&&k>=0&&k<64&&v>=0&&v<=255&&v!=128)seqEdit({SEQ_CELL,uint8_t(a),uint8_t(t),uint8_t(k),uint8_t(v)});
else if(sscanf(b,"len %d %d",&a,&v)==2&&a>=0&&a<4&&(v==16||v==32||v==64))seqEdit({SEQ_LENGTH,uint8_t(a),0,0,uint8_t(v)});
else if(sscanf(b,"swing %d",&a)==1&&a>=0&&a<=45)seqEdit({SEQ_SWING,0,0,0,uint8_t(a)});
else if(sscanf(b,"chain %d",&a)==1&&a>=0&&a<=2)seqEdit({SEQ_CHAIN,0,0,0,uint8_t(a)});
else if(sscanf(b,"mute %d %d",&t,&v)==2&&t>=0&&t<14&&v>=0&&v<=1)seqEdit({SEQ_MUTE,0,uint8_t(t),0,uint8_t(v)});
else if(sscanf(b,"solo %d %d",&t,&v)==2&&t>=0&&t<14&&v>=0&&v<=1)seqEdit({SEQ_SOLO,0,uint8_t(t),0,uint8_t(v)});
else if(sscanf(b,"clear %d %d",&a,&t)==2&&a>=0&&a<4&&t>=0&&t<14)seqEdit({SEQ_CLEAR_TRACK,uint8_t(a),uint8_t(t)});else if(sscanf(b,"rhythm %d",&a)==1&&a>=0&&a<20){s.section=a/10;s.keys=1u<<(a%10);change(s);}else if(sscanf(b,"keys %d",&a)==1&&a>=0&&a<=1023){s.keys=a;change(s);}else if(sscanf(b,"tempo %d",&a)==1&&a>=20&&a<=300){s.tempo=a;change(s);}else if(sscanf(b,"hit %d %d",&a,&v)==2&&a>=0&&a<14&&v>=1&&v<=127)trigger(a,v);else MP_DEBUG_PRINTLN("debug 0/1 | audit start/stop | bench 2..60 | bench abort | mem | touch / touch reset | play | stop | panic | all | reset | rhythm 0..19 | keys 0..1023 | tempo 20..300 | hit 0..13 1..127 | mode original/extended | var 0..3 | cell V T S X | len V N | swing 0..45 | chain 0..2 | mute T 0/1 | solo T 0/1 | clear V T | sound T P X | sound reset T/all | sound list | load K S | save K S | check K S | name TEXT | song I V R | song count N | song enable 0/1 | song play | sd retry | clock internal/external | record 0/1 | tx 0/1 | learn T P/clear/save/load | tracklen V T N | locklevel V T S X | lockpan V T S X | perf V T S X | fx I X/bypass");}n=0;overflow=false;}else if(n<sizeof(b)-1&&!overflow)b[n++]=c;else overflow=true;}}
static void refresh(){uint32_t now=millis();bool changed=dirty;if(dirty){dirty=false;lv_label_set_text(modeLabel,desired.mode?"EXT":"ORIG");selected(modeBtn,desired.mode);lv_label_set_text_fmt(statusLabel,"%u BPM %s",desired.tempo,desired.playing?"RUN":clockStartPending?"WAIT":"STOP");for(unsigned i=0;i<10;i++){lv_label_set_text(keyLabel[i],mp_rhythm(desired.section,i)->name);selected(keyBtn[i],desired.keys&(1u<<i));}for(unsigned i=0;i<2;i++)selected(sectionBtn[i],desired.section==i);selected(playBtn,!desired.mode&&(desired.playing||clockStartPending));lv_label_set_text(playLabel,!desired.mode?(desired.playing?"STOP":clockStartPending?"CANCEL":"START"):"START");origRefreshing=true;unsigned vals[]={desired.tempo,desired.volume,desired.balance,desired.qu,desired.gu,desired.ta};for(unsigned i=0;i<6;i++){lv_slider_set_value(sliders[i],vals[i],LV_ANIM_OFF);lv_label_set_text_fmt(sliderLabel[i],"%s %u%s",sliderNames[i],vals[i],i?"%":"");}origRefreshing=false;}
 if(changed){refreshDesign();refreshLibrary();refreshPerformance();refreshAdvanced();} static uint32_t lastPerf=0;if(visiblePage==8&&now-lastPerf>=250){lastPerf=now;refreshPerformance();}
 static uint32_t lastSongRefresh=0;if(visiblePage==7&&(changed||now-lastSongRefresh>=100)){lastSongRefresh=now;refreshSong();}
 static uint32_t last=0,report=0;if(!changed&&now-last<50)return;last=now;DTPerfStats st;uint32_t h,steps,active,clip;uint8_t sv,ss,nv;portENTER_CRITICAL(&statsMux);st=stats;h=hits;hits=0;steps=stepCount;active=activeMask;clip=clipped;sv=heardVar;ss=heardStep;nv=heardNext;portEXIT_CRITICAL(&statsMux);
 static uint8_t oldV=255,oldS=255,oldN=255;if(changed||sv!=oldV||ss!=oldS||nv!=oldN){refreshPattern(sv,ss,nv,changed);oldV=sv;oldS=ss;oldN=nv;}
 for(unsigned i=0;i<14;i++){if(h&(1u<<i))litUntil[i]=now+130;bool on=(int32_t)(litUntil[i]-now)>0;if(on!=padLit[i]){padLit[i]=on;selected(padBtn[i],on);}}
 
 if(now-report>=2000){report=now;MP_DEBUG_PRINTF("WORKFLOW | next_var=%u pattern_pending=%u kit_slot=%d dirty=0x%X\n",nv,uiPatternPending,loadedKitSlot,unsigned(workflow.unsaved[0]|(workflow.unsaved[1]<<1)|(workflow.unsaved[2]<<2)|(workflow.unsaved[3]<<3)));int32_t pe;portENTER_CRITICAL(&statsMux);pe=phaseFrames;portEXIT_CRITICAL(&statsMux);MP_DEBUG_PRINTF("SYNC | phase=%u error_frames=%ld tick_us=%u pending=%u source=%u\n",phaseActive,(long)pe,midiClock.tickUs,clockStartPending,midiClock.source.owner);MP_DEBUG_PRINTF("PERF | clk=%s lock=%u rec=%u tx=%u tx_drops=%u fx_delay=%u fx_phaser=%u fx_reverb=%u delay_ram=%u\n",extClock?"EXT":"INT",midiClock.locked(micros()),recordArm,txEnable,__atomic_load_n(&txDrops,__ATOMIC_RELAXED),desiredFX.delay,desiredFX.phaser,desiredFX.reverb,synth.fx.delayBuffer!=nullptr);lv_label_set_text_fmt(sysLabel,"44.1 kHz / 256 frames / budget %u us\nDSP avg %u  max %u us\nPRE avg %u  max %u us\nBlocks %u  misses %u  TX errors %u\nQueue drops %u  clips %u\nHeap %u  PSRAM %u\nSteps %u  active 0x%04X  SD %s",BUDGET,st.dspAvg(),st.dspMax,st.workAvg(),st.workMax,st.blocks,st.misses,st.xruns,drops,clip,ESP.getFreeHeap(),ESP.getFreePsram(),steps,active,Board::sdReady()?"OK":"NONE");MP_DEBUG_PRINTF("MP | blocks=%u dsp_avg=%u dsp_max=%u pre_avg=%u pre_max=%u misses=%u tx_errors=%u drops=%u clips=%u heap=%u psram=%u steps=%u active=0x%04X keys=0x%03X section=%u bpm=%u run=%u mode=%u seq_var=%u seq_step=%u\n",st.blocks,st.dspAvg(),st.dspMax,st.workAvg(),st.workMax,st.misses,st.xruns,drops,clip,ESP.getFreeHeap(),ESP.getFreePsram(),steps,active,desired.keys,desired.section,desired.tempo,desired.playing,desired.mode,sv,ss);}
}
static void controlTask(void*){while(!ulTaskNotifyTake(pdTRUE,portMAX_DELAY)){} for(;;){pollMidi();if(!benchBusy())clockService();serviceTx();console();if(benchBusy())benchService();else{libraryService();Board::serviceLVGL();browserService();refresh();}vTaskDelay(1);}}
// A checked boot failure is latched, not converted into an abort/reset loop.
// Both workers remain behind their notification gates until the complete boot succeeds.
static void failBoot(const char *stage,esp_err_t err=ESP_OK){
 bootFailure=stage;
 MP_DEBUG_PRINTF("BOOT FAILED | stage=%s err=%ld (%s) | HALTED; reset after correction\n",stage,long(err),esp_err_to_name(err));
 memoryReport(stage);
 if(audioHandle){vTaskDelete(audioHandle);audioHandle=nullptr;}
 if(controlHandle){vTaskDelete(controlHandle);controlHandle=nullptr;}
 if(libraryHandle){vTaskDelete(libraryHandle);libraryHandle=nullptr;}
 // The I2S channel has not been enabled on any checked failure path except a failed enable call.
 // Do not start a writer or attempt repeated driver initialization.
}
void setup(){
 Serial.begin(115200);
 MP_DEBUG_PRINTF("RTAL POPS-14 V1.0.0 FINAL | OFFICIAL RELEASE | reset_reason=%d\n",int(esp_reset_reason()));
 MP_DEBUG_PRINTF("BUILD | flash=%u sketch=%u free_sketch=%u psram_size=%u cmd_size=%u adapter_size=%u project_size=%u control_storage=%u\n",ESP.getFlashChipSize(),ESP.getSketchSize(),ESP.getFreeSketchSpace(),ESP.getPsramSize(),unsigned(sizeof(MPCommand)),unsigned(sizeof(MPAdapter)),unsigned(sizeof(MPProject)),unsigned(sizeof(MPControlStorage)));
 memoryReport("BOOT_ENTRY");
 // Only non-real-time project/editor/SD state is moved out of static internal SRAM.
 void *raw=heap_caps_malloc(sizeof(MPControlStorage),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(!raw){failBoot("CONTROL_PSRAM_FAIL",ESP_ERR_NO_MEM);return;}
 controlStorage=new(raw) MPControlStorage{};
 memoryReport("CONTROL_PSRAM_READY");
 synth.fx.delayBuffer=(int16_t*)heap_caps_malloc(MPFX::delayFrames*2*sizeof(int16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 synth.seqOut=audioHit;synth.begin();
 MP_DEBUG_PRINTF("FX delay RAM %s | %u bytes\n",synth.fx.delayBuffer?"OK":"UNAVAILABLE",unsigned(MPFX::delayFrames*2*sizeof(int16_t)));
 // Reserve fixed internal resources before display, SD or the eleven LVGL pages.
 commands=xQueueCreate(64,sizeof(MPCommand));txHits=xQueueCreate(128,sizeof(MPTxHit));
 if(!commands||!txHits){failBoot("QUEUE_FAIL",ESP_ERR_NO_MEM);return;}
 memoryReport("PRE_I2S");
 esp_err_t err=setupI2S();if(err!=ESP_OK){failBoot("I2S_INIT_FAIL",err);return;}
 memoryReport("I2S_DMA_READY");
 if(xTaskCreatePinnedToCore(audioTask,"MP_AUDIO",8192,nullptr,configMAX_PRIORITIES-2,&audioHandle,1)!=pdPASS){failBoot("AUDIO_TASK_FAIL",ESP_ERR_NO_MEM);return;}
 if(xTaskCreatePinnedToCore(controlTask,"MP_CONTROL",24576,nullptr,4,&controlHandle,0)!=pdPASS){failBoot("CONTROL_TASK_FAIL",ESP_ERR_NO_MEM);return;}
 if(xTaskCreatePinnedToCore(libraryTask,"MP_LIBRARY",24576,nullptr,2,&libraryHandle,0)!=pdPASS){failBoot("LIBRARY_TASK_FAIL",ESP_ERR_NO_MEM);return;}
 memoryReport("TASKS_RESERVED");
#if MP_USB
 const bool productNameOK=USB.productName("RTAL POPS-14");
 MP_DEBUG_PRINTF("USB product name | %s\n",productNameOK?"SET":"NOT SET (check boot USB configuration)");
 usbMidi.begin();usbReady=USB.begin();
 MP_DEBUG_PRINTF("USB MIDI boot %s\n",usbReady?"OK":"UNAVAILABLE");
#endif
 Serial1.begin(31250,SERIAL_8N1,PIN_MIDI_RX,PIN_MIDI_TX);
 memoryReport("PRE_BOARD");
 if(!Board::begin()){failBoot("BOARD_FAIL");return;}
 memoryReport("POST_BOARD");
 // Display before opening the audio/control boot gates. No runtime splash delay.
 const bool splashOK=Board::showSplashRGB565(POPS14_SPLASH,POPS14_SPLASH_W,POPS14_SPLASH_H);
 const uint32_t splashStart=millis();
 MP_DEBUG_PRINTF("SPLASH | %s | 480x272 RGB565 flash\n",splashOK?"DRAWN":"SKIPPED");
 controlStorage->store.begin(Board::sdReady());
 if(controlStorage->store.ready){unsigned conflicts=0;bool loaded=MPLearnStore::load(midiLearn,&conflicts);MP_DEBUG_PRINTF("LEARN boot %s conflicts_skipped=%u\n",loaded?"LOADED":"DEFAULT",conflicts);}
 if(splashOK){const uint32_t elapsed=millis()-splashStart;if(elapsed<1500u)delay(1500u-elapsed);}
 // Discard touches held during the splash before enabling normal input.
 Board::suppressTouchUntilReleased();
 memoryReport("PRE_GUI");
 guiBegin();Board::serviceLVGL();memoryReport("POST_GUI");
 // Provisional floor for subsequent internal allocations, not an audio guarantee.
 if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<16384 ||
    heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<4096){failBoot("POST_GUI_RAM_LOW",ESP_ERR_NO_MEM);return;}
 err=i2s_channel_enable(tx_chan);if(err!=ESP_OK){failBoot("I2S_ENABLE_FAIL",err);return;}
 xTaskNotifyGive(audioHandle);xTaskNotifyGive(controlHandle);
 memoryReport("TASKS_STARTED");
 MP_DEBUG_PRINTLN("RTAL POPS-14 V1.0.0 FINAL READY | audit start/stop | bench 2..60 / mem / touch | original + extended + sound/mixer + library/song + performance/FX + advanced | 44.1k/256 | MIDI OMNI | 115200");
}
void loop(){
 if(bootFailure){MP_DEBUG_PRINTF("BOOT HALTED | stage=%s | reset required\n",bootFailure);delay(5000);}
 else delay(1000);
}
