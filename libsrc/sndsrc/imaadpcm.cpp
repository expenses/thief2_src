////////////////////////////////////////////////////////////////////////
//
// (c) 1996 Looking Glass Technologies Inc.
// Pat McElhatton
//
// Module name: IMA ADPCM definitions
// File name: imaadpcm.h
//
// Description: IMA ADPCM (aka DVI) compress/decompress definitions
//
////////////////////////////////////////////////////////////////////////

/**************************************************************************

	Program to read in and code digitized stereo audio
  	using Intel/DVI's implementation of the classic ADPCM algorithm
	described in the following references:
	
   N. S. Jayant, "Adaptive Quantization With a One Word Memory,"
   Bell System Tech. J., pp. 119-1144, Sep. 1973

   L. R. Rabiner / R. W. Schafer, Digital Processing of Speech
   Signals, Prentice Hall, 1978

 	Mark Stout, Compaq Computer, 1/92

  4-feb-92     patmc    Broken into routines
  11-jul-96    patmc    converted to C++

****************************************************************************/

#include "imaadpcm.h"

static int indextab[16] = {-1,-1,-1,-1, 2, 4, 6, 8,
			     -1,-1,-1,-1, 2, 4, 6, 8};

static int steptab[89]={
    7,   8,   9,  10,  11,  12,  13, 14, /* DVI exten. */
   16,  17,  19,  21,  23,  25,  28,	/* OKI lookup table */
   31,  34,  37,  41,  45,  50,  55,
   60,  66,  73,  80,  88,  97, 107,
   118, 130, 143, 157, 173, 190, 209,
   230, 253, 279, 307, 337, 371, 408,
   449, 494, 544, 598, 658, 724, 796,
   876, 963,1060,1166,1282,1411,1552,

			   1707,1878,						/* DVI exten. */

			   2066,2272,2499,2749,3024,3327,3660,4026,
			   4428,4871,5358,5894,6484,7132,7845,8630,
			   9493,10442,11487,12635,13899,15289,16818,
			   18500,20350,22385,24623,27086,29794,32767
			   };


IMA_ADPCM::IMA_ADPCM( void )
   : mFlags(0),
     mNybbleToggle(0),
     mStereoChunkIndex(0),
     mCh1PredictedSample(0),
     mCh1Index(0),
     mCh1SpareNybble(0),
     mCh2PredictedSample(0),
     mCh2Index(0),
     mCh2SpareNybble(0)
{
}


IMA_ADPCM::~IMA_ADPCM( void )
{
}


/* 
 * initialize compressor state
 */
void
IMA_ADPCM::Init(
               BOOL  stereo,
               int   predSample1,
               int   index1,
               int   predSample2,
               int   index2
               )
{
   if (index1 < 0) index1 = 0;
   else if (index1 > 88) index1 = 88;
   if (index2 < 0) index2 = 0;
   else if (index2 > 88) index2 = 88;
   if ( stereo ) {
      mFlags |= kIMAADPCM_FlagStereo;
   }
   mCh1Index = index1;
   mNybbleToggle = 0;
   mStereoChunkIndex = 0;
   mCh1SpareNybble = 0;
   mCh2Index = index2;
   mCh1PredictedSample = predSample1;
   mCh2PredictedSample = predSample2;
   mCh2SpareNybble = 0;
}


/*
 * get compressor state packed into a longword
 */
#if 0
unsigned long 
IMA_ADPCM::GetState( void )
{
   unsigned short hiWord;
   unsigned long val;

   val = mPredictedSample & 0xFFFF;
   hiWord = (unsigned short) ((mIndex & 0xFF) | ((mSpareNybble & 0xF0) << 4)
      | ((mNybbleToggle & 1) << 12));
   return val | (hiWord << 16);
}


/*
 * set compressor state from packed longword
 */
void
IMA_ADPCM::SetState( unsigned long state )
{
   short val = (short) (state & 0xFFFF);

   mPredictedSample = val;
   state >>= 16;
   mIndex = state & 0xFF;
   mSpareNybble = (state >> 4) & 0xF0;
   mNybbleToggle = (state >> 12) & 1;
}
#endif


/*
 * compress a short block of size numSamples
 *  returns # of bytes written to outBlock
 */
long
IMA_ADPCM::Compress(
                   short      *inBlock,
                   char       *outBlock,
                   long       numSamples
                   )
{
   int   inSampleIndex, outSampleIndex;

   int   code;           /* 4-bit quantized difference */ 
   long  diff;           /* difference between 2 consecutive samples */
   long  pdiff;          /* difference between 2 consecutive samples */
   int step;             /* step sizes at encoding and decoding portion */

   outSampleIndex = 0;

   /* process buffer */
   for (inSampleIndex = 0; inSampleIndex < numSamples; inSampleIndex++)    {

      step = steptab[mCh1Index];
      /* difference between actual sample & predicted value */
      diff = (long)inBlock[ inSampleIndex] - mCh1PredictedSample;

      if( diff < 0 ) {
         code=8;
         diff = -diff;
      } else {
         code=0; 			/* set sign bit */
      }
      pdiff = 0;

      if( diff >= step ){
         code |= 4;
         diff -= step;
         pdiff += steptab[mCh1Index];
      }
      if( diff >= (step >> 1) ){
         code |= 2;
         diff -= (step >> 1);
         pdiff += (step >> 1);
      }
      if( diff >= (step >> 2) ){
         code |= 1;
         diff -= (step >> 2);
         pdiff += (step >> 2);
      }
      pdiff += (step >> 3);
      if ( code & 8 ) {
         pdiff = -pdiff;
      }

      /* lower 4-bit of code can be sent out or stored at this point */

      if ( mNybbleToggle ) {
         outBlock[ outSampleIndex ] = (char) (mCh1SpareNybble + (code & 0xF));
         outSampleIndex++;
      } else {
         /* hiNybble is even sample */
         mCh1SpareNybble = code << 4;
      }
      mNybbleToggle ^= 1;

      /* compute new sample estimate mCh1PredictedSample */
      mCh1PredictedSample += pdiff;

      if (mCh1PredictedSample <= 32767) {
         if (mCh1PredictedSample < -32768)
            mCh1PredictedSample = -32768;
      } else
         mCh1PredictedSample = 32767;

      /* compute new stepsize step */
      mCh1Index += indextab[code];
      if (mCh1Index >= 0) {
         if (mCh1Index > 88) mCh1Index = 88;
      } else
         mCh1Index = 0;
   }

   return outSampleIndex;
}

/*
 * end compression - flush last nybble, if any to buffer
 * return # of bytes written to buffer (0 or 1)
 */
long
IMA_ADPCM::EndCompress(
                      char *outBlock
                      )
{
   if ( mNybbleToggle ) {
      *outBlock = (char) mCh1SpareNybble;
      return 1;
   } else {
      return 0;
   }
}


// decode difference for each (code, step index) pair
static const int difftab[16][89] = {
   {
      0, 1, 1, 1, 1, 1, 1, 1, 2, 2,
      2, 2, 2, 3, 3, 3, 4, 4, 5, 5,
      6, 6, 7, 8, 9, 10, 11, 12, 13, 14,
      16, 17, 19, 21, 23, 26, 28, 31, 34, 38,
      42, 46, 51, 56, 61, 68, 74, 82, 90, 99,
      109, 120, 132, 145, 160, 176, 194, 213, 234, 258,
      284, 312, 343, 378, 415, 457, 503, 553, 608, 669,
      736, 810, 891, 980, 1078, 1186, 1305, 1435, 1579, 1737,
      1911, 2102, 2312, 2543, 2798, 3077, 3385, 3724, 4095
   },
   {
      1, 3, 3, 3, 3, 4, 4, 4, 6, 6,
      6, 7, 7, 9, 10, 10, 12, 13, 15, 16,
      18, 19, 22, 24, 27, 30, 33, 36, 39, 43,
      48, 52, 58, 64, 70, 78, 85, 94, 103, 114,
      126, 138, 153, 168, 184, 204, 223, 246, 271, 298,
      328, 360, 397, 436, 480, 528, 582, 639, 703, 774,
      852, 936, 1030, 1134, 1246, 1372, 1509, 1660, 1825, 2008,
      2209, 2431, 2674, 2941, 3235, 3559, 3915, 4306, 4737, 5211,
      5733, 6306, 6937, 7630, 8394, 9232, 10156, 11172, 12286
   },
   {
      3, 5, 5, 6, 6, 7, 7, 8, 10, 10,
      11, 12, 13, 15, 17, 18, 21, 22, 25, 27,
      31, 33, 37, 41, 45, 50, 55, 60, 66, 73,
      81, 88, 97, 107, 118, 130, 143, 157, 173, 191,
      210, 231, 255, 280, 308, 340, 373, 411, 452, 497,
      547, 601, 662, 728, 801, 881, 970, 1066, 1173, 1291,
      1420, 1561, 1717, 1890, 2078, 2287, 2516, 2767, 3043, 3348,
      3683, 4052, 4457, 4902, 5393, 5932, 6526, 7178, 7896, 8686,
      9555, 10511, 11562, 12718, 13990, 15388, 16928, 18621, 20478
   },
   {
      4, 7, 7, 8, 8, 10, 10, 11, 14, 14,
      15, 17, 18, 21, 24, 25, 29, 31, 35, 38,
      43, 46, 52, 57, 63, 70, 77, 84, 92, 102,
      113, 123, 136, 150, 165, 182, 200, 220, 242, 267,
      294, 323, 357, 392, 431, 476, 522, 575, 633, 696,
      766, 841, 927, 1019, 1121, 1233, 1358, 1492, 1642, 1807,
      1988, 2185, 2404, 2646, 2909, 3202, 3522, 3874, 4260, 4687,
      5156, 5673, 6240, 6863, 7550, 8305, 9136, 10049, 11054, 12160,
      13377, 14715, 16187, 17805, 19586, 21543, 23699, 26069, 28669
   },
   {
      7, 9, 10, 11, 12, 13, 14, 15, 18, 19,
      21, 23, 25, 28, 31, 34, 38, 41, 46, 50,
      56, 61, 67, 74, 82, 90, 99, 109, 120, 132,
      146, 160, 176, 194, 213, 235, 258, 284, 313, 345,
      379, 417, 459, 505, 555, 612, 672, 740, 814, 895,
      985, 1083, 1192, 1311, 1442, 1587, 1746, 1920, 2112, 2324,
      2556, 2811, 3092, 3402, 3742, 4117, 4529, 4981, 5479, 6027,
      6630, 7294, 8023, 8825, 9708, 10679, 11747, 12922, 14214, 15636,
      17200, 18920, 20812, 22893, 25183, 27700, 30471, 33518, 36862
   },
   {
      8, 11, 12, 13, 14, 16, 17, 18, 22, 23,
      25, 28, 30, 34, 38, 41, 46, 50, 56, 61,
      68, 74, 82, 90, 100, 110, 121, 133, 146, 161,
      178, 195, 215, 237, 260, 287, 315, 347, 382, 421,
      463, 509, 561, 617, 678, 748, 821, 904, 995, 1094,
      1204, 1323, 1457, 1602, 1762, 1939, 2134, 2346, 2581, 2840,
      3124, 3435, 3779, 4158, 4573, 5032, 5535, 6088, 6696, 7366,
      8103, 8915, 9806, 10786, 11865, 13052, 14357, 15793, 17372, 19110,
      21022, 23124, 25437, 27980, 30779, 33855, 37242, 40966, 45053
   },
   {
      10, 13, 14, 16, 17, 19, 20, 22, 26, 27,
      30, 33, 36, 40, 45, 49, 55, 59, 66, 72,
      81, 88, 97, 107, 118, 130, 143, 157, 173, 191,
      211, 231, 254, 280, 308, 339, 373, 410, 452, 498,
      547, 602, 663, 729, 802, 884, 971, 1069, 1176, 1293,
      1423, 1564, 1722, 1894, 2083, 2292, 2522, 2773, 3051, 3357,
      3692, 4060, 4466, 4914, 5405, 5947, 6542, 7195, 7914, 8706,
      9577, 10536, 11589, 12747, 14023, 15425, 16968, 18665, 20531, 22585,
      24844, 27329, 30062, 33068, 36375, 40011, 44014, 48415, 53245
   },
   {
      11, 15, 16, 18, 19, 22, 23, 25, 30, 31,
      34, 38, 41, 46, 52, 56, 63, 68, 76, 83,
      93, 101, 112, 123, 136, 150, 165, 181, 199, 220,
      243, 266, 293, 323, 355, 391, 430, 473, 521, 574,
      631, 694, 765, 841, 925, 1020, 1120, 1233, 1357, 1492,
      1642, 1804, 1987, 2185, 2403, 2644, 2910, 3199, 3520, 3873,
      4260, 4684, 5153, 5670, 6236, 6862, 7548, 8302, 9131, 10045,
      11050, 12157, 13372, 14708, 16180, 17798, 19578, 21536, 23689, 26059,
      28666, 31533, 34687, 38155, 41971, 46166, 50785, 55863, 61436
   },
   {
      0, -1, -1, -1, -1, -1, -1, -1, -2, -2,
      -2, -2, -2, -3, -3, -3, -4, -4, -5, -5,
      -6, -6, -7, -8, -9, -10, -11, -12, -13, -14,
      -16, -17, -19, -21, -23, -26, -28, -31, -34, -38,
      -42, -46, -51, -56, -61, -68, -74, -82, -90, -99,
      -109, -120, -132, -145, -160, -176, -194, -213, -234, -258,
      -284, -312, -343, -378, -415, -457, -503, -553, -608, -669,
      -736, -810, -891, -980, -1078, -1186, -1305, -1435, -1579, -1737,
      -1911, -2102, -2312, -2543, -2798, -3077, -3385, -3724, -4095
   },
   {
      -1, -3, -3, -3, -3, -4, -4, -4, -6, -6,
      -6, -7, -7, -9, -10, -10, -12, -13, -15, -16,
      -18, -19, -22, -24, -27, -30, -33, -36, -39, -43,
      -48, -52, -58, -64, -70, -78, -85, -94, -103, -114,
      -126, -138, -153, -168, -184, -204, -223, -246, -271, -298,
      -328, -360, -397, -436, -480, -528, -582, -639, -703, -774,
      -852, -936, -1030, -1134, -1246, -1372, -1509, -1660, -1825, -2008,
      -2209, -2431, -2674, -2941, -3235, -3559, -3915, -4306, -4737, -5211,
      -5733, -6306, -6937, -7630, -8394, -9232, -10156, -11172, -12286
   },
   {
      -3, -5, -5, -6, -6, -7, -7, -8, -10, -10,
      -11, -12, -13, -15, -17, -18, -21, -22, -25, -27,
      -31, -33, -37, -41, -45, -50, -55, -60, -66, -73,
      -81, -88, -97, -107, -118, -130, -143, -157, -173, -191,
      -210, -231, -255, -280, -308, -340, -373, -411, -452, -497,
      -547, -601, -662, -728, -801, -881, -970, -1066, -1173, -1291,
      -1420, -1561, -1717, -1890, -2078, -2287, -2516, -2767, -3043, -3348,
      -3683, -4052, -4457, -4902, -5393, -5932, -6526, -7178, -7896, -8686,
      -9555, -10511, -11562, -12718, -13990, -15388, -16928, -18621, -20478
   },
   {
      -4, -7, -7, -8, -8, -10, -10, -11, -14, -14,
      -15, -17, -18, -21, -24, -25, -29, -31, -35, -38,
      -43, -46, -52, -57, -63, -70, -77, -84, -92, -102,
      -113, -123, -136, -150, -165, -182, -200, -220, -242, -267,
      -294, -323, -357, -392, -431, -476, -522, -575, -633, -696,
      -766, -841, -927, -1019, -1121, -1233, -1358, -1492, -1642, -1807,
      -1988, -2185, -2404, -2646, -2909, -3202, -3522, -3874, -4260, -4687,
      -5156, -5673, -6240, -6863, -7550, -8305, -9136, -10049, -11054, -12160,
      -13377, -14715, -16187, -17805, -19586, -21543, -23699, -26069, -28669
   },
   {
      -7, -9, -10, -11, -12, -13, -14, -15, -18, -19,
      -21, -23, -25, -28, -31, -34, -38, -41, -46, -50,
      -56, -61, -67, -74, -82, -90, -99, -109, -120, -132,
      -146, -160, -176, -194, -213, -235, -258, -284, -313, -345,
      -379, -417, -459, -505, -555, -612, -672, -740, -814, -895,
      -985, -1083, -1192, -1311, -1442, -1587, -1746, -1920, -2112, -2324,
      -2556, -2811, -3092, -3402, -3742, -4117, -4529, -4981, -5479, -6027,
      -6630, -7294, -8023, -8825, -9708, -10679, -11747, -12922, -14214, -15636,
      -17200, -18920, -20812, -22893, -25183, -27700, -30471, -33518, -36862
   },
   {
      -8, -11, -12, -13, -14, -16, -17, -18, -22, -23,
      -25, -28, -30, -34, -38, -41, -46, -50, -56, -61,
      -68, -74, -82, -90, -100, -110, -121, -133, -146, -161,
      -178, -195, -215, -237, -260, -287, -315, -347, -382, -421,
      -463, -509, -561, -617, -678, -748, -821, -904, -995, -1094,
      -1204, -1323, -1457, -1602, -1762, -1939, -2134, -2346, -2581, -2840,
      -3124, -3435, -3779, -4158, -4573, -5032, -5535, -6088, -6696, -7366,
      -8103, -8915, -9806, -10786, -11865, -13052, -14357, -15793, -17372, -19110,
      -21022, -23124, -25437, -27980, -30779, -33855, -37242, -40966, -45053
   },
   {
      -10, -13, -14, -16, -17, -19, -20, -22, -26, -27,
      -30, -33, -36, -40, -45, -49, -55, -59, -66, -72,
      -81, -88, -97, -107, -118, -130, -143, -157, -173, -191,
      -211, -231, -254, -280, -308, -339, -373, -410, -452, -498,
      -547, -602, -663, -729, -802, -884, -971, -1069, -1176, -1293,
      -1423, -1564, -1722, -1894, -2083, -2292, -2522, -2773, -3051, -3357,
      -3692, -4060, -4466, -4914, -5405, -5947, -6542, -7195, -7914, -8706,
      -9577, -10536, -11589, -12747, -14023, -15425, -16968, -18665, -20531, -22585,
      -24844, -27329, -30062, -33068, -36375, -40011, -44014, -48415, -53245
   },
   {
      -11, -15, -16, -18, -19, -22, -23, -25, -30, -31,
      -34, -38, -41, -46, -52, -56, -63, -68, -76, -83,
      -93, -101, -112, -123, -136, -150, -165, -181, -199, -220,
      -243, -266, -293, -323, -355, -391, -430, -473, -521, -574,
      -631, -694, -765, -841, -925, -1020, -1120, -1233, -1357, -1492,
      -1642, -1804, -1987, -2185, -2403, -2644, -2910, -3199, -3520, -3873,
      -4260, -4684, -5153, -5670, -6236, -6862, -7548, -8302, -9131, -10045,
      -11050, -12157, -13372, -14708, -16180, -17798, -19578, -21536, -23689, -26059,
      -28666, -31533, -34687, -38155, -41971, -46166, -50785, -55863, -61436
   }
};

// stereo input interleaves 4 bytes (8 samples) per channel
static const int stereoskiptab[4] = { 0, 0, 0, 4 };

// step index clamped to 0..88, biased by one entry so -1 is valid
static const int indexclamptab[98] = {
   0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
   13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,
   27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
   41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54,
   55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68,
   69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82,
   83, 84, 85, 86, 87, 88, 88, 88, 88, 88, 88, 88, 88, 88
};

#define IMA_DECODE(pred, index, code) \
   do { \
      pred += difftab[code][index]; \
      if (pred < -32768) \
         pred = -32768; \
      if (pred > 32767) \
         pred = 32767; \
      index = (short)indexclamptab[indextab[code] + index + 1]; \
   } while (0)

/*
 * decompress a short block of size numSamples
 *  returns # of bytes consumed from inBlock
 */
long
IMA_ADPCM::Decompress(
                     char        *inBlock,
                     short       *outBlock,
                     long        numSamples
                     )
{
   long inByteIndex = 0;
   long odd;
   int code;                /* 4-bit quantized difference */

   if (numSamples > 0) {
      if (!(mFlags & kIMAADPCM_FlagStereo)) {
         if ( mNybbleToggle ) {
            /* finish the byte left over from the last call */
            code = mCh1SpareNybble >> 4;
            IMA_DECODE(mCh1PredictedSample, mCh1Index, code);
            *outBlock++ = (short) mCh1PredictedSample;
            mNybbleToggle = 0;
            numSamples--;
         }

         odd = numSamples & 1;
         numSamples >>= 1;
         if (numSamples) {
            short index = mCh1Index;
            long predicted = mCh1PredictedSample;

            do {
               short nybbles = (uchar) inBlock[ inByteIndex ];

               // NOTE: The nybble order for PCs is opposite from Unix
               // Unix has high nybble first, PCs have low nybble first
               code = nybbles & 0xF;
               IMA_DECODE(predicted, index, code);
               inByteIndex++;
               code = nybbles >> 4;
               outBlock[0] = (short) predicted;
               IMA_DECODE(predicted, index, code);
               numSamples--;
               outBlock[1] = (short) predicted;
               outBlock += 2;
            } while (numSamples > 0);

            mCh1PredictedSample = predicted;
            mCh1Index = index;
            mNybbleToggle = 0;
         }

         if (odd) {
            mCh1SpareNybble = (uchar) inBlock[ inByteIndex ];
            code = mCh1SpareNybble & 0xF;
            IMA_DECODE(mCh1PredictedSample, mCh1Index, code);
            *outBlock = (short) mCh1PredictedSample;
            mNybbleToggle = 1;
            return inByteIndex + 1;
         }
      } else {
         if ( mNybbleToggle ) {
            code = mCh1SpareNybble >> 4;
            IMA_DECODE(mCh1PredictedSample, mCh1Index, code);
            outBlock[0] = (short) mCh1PredictedSample;
            code = mCh2SpareNybble >> 4;
            IMA_DECODE(mCh2PredictedSample, mCh2Index, code);
            outBlock[1] = (short) mCh2PredictedSample;
            outBlock += 2;
            mNybbleToggle = 0;
            numSamples--;
         }

         odd = numSamples & 1;
         numSamples >>= 1;
         if (numSamples) {
            short index2 = mCh2Index;
            long predicted1 = mCh1PredictedSample;
            short index1 = mCh1Index;
            long predicted2 = mCh2PredictedSample;
            ulong chunkIndex = mStereoChunkIndex;

            do {
               short nybbles1 = (uchar) inBlock[ inByteIndex ];
               short nybbles2;

               code = nybbles1 & 0xF;
               IMA_DECODE(predicted1, index1, code);
               outBlock[0] = (short) predicted1;
               nybbles2 = (uchar) inBlock[ inByteIndex + 4 ];
               code = nybbles2 & 0xF;
               IMA_DECODE(predicted2, index2, code);
               outBlock[1] = (short) predicted2;

               // stereo - channels are interleaved every 8 samples
               inByteIndex += 1 + stereoskiptab[chunkIndex & 3];
               chunkIndex++;

               code = nybbles1 >> 4;
               IMA_DECODE(predicted1, index1, code);
               outBlock[2] = (short) predicted1;
               code = nybbles2 >> 4;
               IMA_DECODE(predicted2, index2, code);
               numSamples--;
               outBlock[3] = (short) predicted2;
               outBlock += 4;
            } while (numSamples > 0);

            mCh1PredictedSample = predicted1;
            mCh2PredictedSample = predicted2;
            mCh2Index = index2;
            mNybbleToggle = 0;
            mStereoChunkIndex = chunkIndex;
            mCh1Index = index1;
         }

         if (odd) {
            mCh1SpareNybble = (uchar) inBlock[ inByteIndex ];
            code = mCh1SpareNybble & 0xF;
            IMA_DECODE(mCh1PredictedSample, mCh1Index, code);
            outBlock[0] = (short) mCh1PredictedSample;
            mCh2SpareNybble = (uchar) inBlock[ inByteIndex + 4 ];
            code = mCh2SpareNybble & 0xF;
            IMA_DECODE(mCh2PredictedSample, mCh2Index, code);
            outBlock[1] = (short) mCh2PredictedSample;
            inByteIndex += 1 + stereoskiptab[mStereoChunkIndex & 3];
            mStereoChunkIndex++;
            mNybbleToggle = 1;
         }
      }
   }

   // return # of bytes consumed
   return inByteIndex;
}


//
// decompress a block of IMA ADPCM data (RIFF WAVE block format)
//
#if 0
long
DecompressIMABlock(
                   char          *pInBuff,
                   short         *pOutBuff,
                   long          nSamples,
                   int           nChannels
                   )
{
   IMA_ADPCM       leftDecomp, rightDecomp;
   IMAHeaderWord  *pIMAHdr;

   // Each block starts with a IMAHeaderWord, which contains
   // the predicted first sample of the block and the stepsize
   // index.  Note that 
   if ( nSamples > 1 ) {
      switch( nChannels ) {
         case 1:
            // decompress a block
            pIMAHdr = (IMAHeaderWord *) pInBuff;
            pOutBuff[0] = pIMAHdr->curValue;
            leftDecomp.Init( pIMAHdr->curValue, pIMAHdr->stepIndex );
            leftDecomp.Decompress( pInBuff + sizeof(IMAHeaderWord),
                                   pOutBuff + 1, nSamples - 1 );
            break;
         case 2:
            // stereo - channels are interleaved every 8 samples
            // TBD!
            leftDecomp.Init( pIMAHdr->curValue, pIMAHdr->stepIndex );
            rightDecomp.Init( pIMAHdr->curValue, pIMAHdr->stepIndex );
            break;
         default:
            return -1;
      }
   }
   return nSamples;
}
#endif


//
// decompress the start of a block of IMA ADPCM data (RIFF WAVE block format)
//  returns # of bytes consumed
//
long
IMA_ADPCM::DecompressBlock( BOOL          isStereo,
                            char          *pInBuff,
                            short         *pOutBuff,
                            long          nSamples )
{
   IMAHeaderWord  *pIMAHdr1, *pIMAHdr2;
   long bytesEaten;

   // This is first fetch in this block, so we must set
   // the decompressor state from the header word(s) at the
   // start of the block
   pIMAHdr1 = (IMAHeaderWord *) pInBuff;
   *pOutBuff++ = pIMAHdr1->curValue;
   pInBuff += sizeof(IMAHeaderWord);
   bytesEaten = sizeof(IMAHeaderWord);
   if ( isStereo ) {
      pIMAHdr2 = (IMAHeaderWord *) pInBuff;
      *pOutBuff++ = pIMAHdr2->curValue;
      pInBuff += sizeof(IMAHeaderWord);
      bytesEaten = 2 * sizeof(IMAHeaderWord);
   }
   if ( nSamples > 1 ) {
      if ( isStereo ) {
         Init( TRUE, pIMAHdr1->curValue, pIMAHdr1->stepIndex,
               pIMAHdr2->curValue, pIMAHdr2->stepIndex );
      } else {
         Init( FALSE, pIMAHdr1->curValue, pIMAHdr1->stepIndex, 0, 0 );
      }
      return Decompress( pInBuff, pOutBuff, nSamples - 1 ) + bytesEaten;
   }

   return bytesEaten;
}


//
// decompress a block of IMA ADPCM data (RIFF WAVE block format)
//  returns ptr to next byte in input buffer
//
char *
DecompressIMABlkPartial( cSndDecoder   *pDecoder,
                           BOOL          isStereo,
                           char          *pInBuff,
                           short         *pOutBuff,
                           long          nSamples,
                           BOOL          getHeader )
{
   if ( getHeader ) {
      return pInBuff + pDecoder->DecompressBlock( isStereo, pInBuff, pOutBuff, nSamples );
   }
   return pInBuff + pDecoder->Decompress( pInBuff, pOutBuff, nSamples );
}
