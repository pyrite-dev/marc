#include <fenv.h>
#include <string.h>

int feclearexcept(int excepts) {
	(void)excepts;
	return 0;
}

int fegetexceptflag(fexcept_t* flagp, int excepts) {
	(void)excepts;
	if(flagp == NULL) return -1;
	*flagp = 0;
	return 0;
}

int feraiseexcept(int excepts) {
	(void)excepts;
	return 0;
}

int fesetexceptflag(const fexcept_t* flagp, int excepts) {
	(void)excepts;
	return flagp == NULL ? -1 : 0;
}

int fetestexcept(int excepts) {
	(void)excepts;
	return 0;
}

int fegetround(void) {
	return FE_TONEAREST;
}

int fesetround(int round) {
	return round == FE_TONEAREST ? 0 : -1;
}

int fegetenv(fenv_t* envp) {
	if(envp == NULL) return -1;
	memset(envp, 0, sizeof(*envp));
	return 0;
}

int feholdexcept(fenv_t* envp) {
	if(envp == NULL) return -1;
	memset(envp, 0, sizeof(*envp));
	return 0;
}

int fesetenv(const fenv_t* envp) {
	return envp == NULL ? -1 : 0;
}

int feupdateenv(const fenv_t* envp) {
	return envp == NULL ? -1 : 0;
}
