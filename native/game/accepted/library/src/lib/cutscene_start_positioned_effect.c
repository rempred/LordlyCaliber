/*
 * Start the cutscene effect selected by script command 0x80000009.
 * Store the three position words and create a task from D_80239110.
 */
typedef signed int s32;
typedef float f32;

typedef union {
  f32 value;
  s32 word;
} FloatWord;

extern s32 e09_byte_80220F68;
extern s32 e09_pointer_80220F6C;
extern s32 e09_u16_80220F70;
typedef s32 (*EffectHandler)(unsigned short, unsigned char *);
extern const EffectHandler D_80239110[];
void *func_00262910(void *fn, void *after);
void *func_002A7010(s32 i, f32 a, f32 b, f32 c)
{
  EffectHandler *handler;
  FloatWord first;
  FloatWord second;
  FloatWord third;

  /* The effect inputs receive the three argument words unchanged. */
  first.value = a;
  e09_byte_80220F68 = first.word;
  handler = (EffectHandler *)&D_80239110[i];
  second.value = b;
  e09_pointer_80220F6C = second.word;
  third.value = c;
  e09_u16_80220F70 = third.word;
  return func_00262910((void *)*handler, 0);
}
