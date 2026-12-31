// for dma_cache_test.cpp: the names of the chip's drivers that SpiBus.cpp uses
#define __BSS(x)
#define DMA_CSR_DREQ(x) ((uint16_t)8)
#define DMA_CSR_ESG_MASK 16u
#define DMA_CSR_DREQ_MASK 8u
#define DMA_CR_HALT_MASK 32u
#define DMA_ATTR_SSIZE(x) ((uint16_t)((x) << 8))
#define DMA_ATTR_DSIZE(x) ((uint16_t)(x))
#define FSL_FEATURE_EDMA_MODULE_CHANNEL 32
#define FSL_FEATURE_MEMORY_HAS_ADDRESS_OFFSET 0
#define LPSPI_FSR_TXCOUNT_MASK 31u
#define LPSPI_FSR_TXCOUNT_SHIFT 0
#define LPSPI_FSR_RXCOUNT_MASK 0x1F0000u
#define LPSPI_SR_MBF_MASK (1u << 24)
#define LPSPI_PARAM_TXFIFO_MASK 255u
#define LPSPI_PARAM_TXFIFO_SHIFT 0
#define LPSPI_TCR_FRAMESZ_MASK 0xFFFu
#define LPSPI_TCR_FRAMESZ(x) ((x) & 0xFFFu)
#define LPSPI_TCR_BYSW_MASK (1u << 22)
#define LPSPI_TCR_RXMSK_MASK (1u << 19)
#define LPSPI_TCR_TXMSK_MASK (1u << 18)
#define LPSPI_TCR_CONT_MASK (1u << 21)
#define LPSPI_TCR_CONTC_MASK (1u << 20)
#define LPSPI_TCR_PCS_MASK (3u << 24)
#define LPSPI_TCR_PCS(x) ((uint32_t)(x) << 24)
#define LPSPI_FCR_TXWATER_MASK 15u
#define LPSPI_FCR_TXWATER(x) ((x) & 15u)
enum { kEDMA_TransferSize4Bytes = 2, kEDMA_DoneFlag = 1, kEDMA_ErrorFlag = 2, kEDMA_InterruptFlag = 4, kDmaRequestMuxLPSPI4Tx = 1, kLPSPI_TxDmaEnable = 1, kCLOCK_LpspiClkRoot = 0 };
struct edma_transfer_config_t { uint32_t srcAddr, destAddr; int srcTransferSize, destTransferSize; int16_t srcOffset, destOffset; uint32_t minorLoopBytes, majorLoopCounts; };
typedef int lpspi_which_pcs_t; typedef int lpspi_clock_phase_t;
struct lpspi_master_config_t { uint32_t baudRate, pcsToSckDelayInNanoSec, lastSckToPcsDelayInNanoSec, betweenTransferDelayInNanoSec; int whichPcs, cpha; };
static int muxed; static int* const DMAMUX = &muxed;
static void DMAMUX_Init(int*) {} static void DMAMUX_SetSource(int*, int, int) {} static void DMAMUX_EnableChannel(int*, int) {}
static void EDMA_DisableChannelRequest(DMA_Type* d, int c) { d->ERQ &= ~(1u << c); } static void EDMA_EnableChannelRequest(DMA_Type* d, int c) { d->ERQ |= 1u << c; }
static void EDMA_ClearChannelStatusFlags(DMA_Type* d, int c, int f) { if (f & kEDMA_ErrorFlag) d->ERR.raw &= ~(1u << c); }
static void LPSPI_EnableDMA(LPSPI_Type* s, uint32_t m) { s->DER = s->DER | m; } static void LPSPI_DisableDMA(LPSPI_Type* s, uint32_t m) { s->DER = s->DER & ~m; }
static void LPSPI_FlushFifo(LPSPI_Type*, bool tx, bool) { if (tx) fifo.clear(); }
static uint32_t CLOCK_GetClockRootFreq(int) { return 0; } static void LPSPI_Enable(LPSPI_Type*, bool) {} static void LPSPI_MasterGetDefaultConfig(lpspi_master_config_t*) {}
static void LPSPI_MasterInit(LPSPI_Type* s, lpspi_master_config_t*, uint32_t) { fcr = 0; tcr = 7; }
static void LPSPI_Reset(LPSPI_Type* s) { s->CR = 2; fcr = der = 0; tcr = 7; }
static volatile uint32_t& msTicks = (volatile uint32_t&)ms;
