#ifndef UNITTESTS_HPP
#define UNITTESTS_HPP

#include <unistd.h>
#include <iostream>

#define VT220_RESET "\x1B[0m"
#define VT220_RED   "\x1B[31m"
#define VT220_GREEN "\x1B[32m"

#define TEST_EQUALS(got, expected) 	{ \
		pid_t pid; \
		if ( (pid = fork()) == 0 ) { \
			auto _expected = expected; \
			auto _got = got; \
			std::cout << "\t" << __FILE__ << "[line #" << __LINE__ << "] " << #expected << " " << #got << "..."; \
			if ( _got == _expected ) { \
				std::cout << VT220_GREEN << "PASSED." << VT220_RESET << "\n"; \
			} else { \
				std::cout << VT220_RED << "FAILED. Expected \"" << _expected << "\" but got \"" << _got << "\"" << VT220_RESET << std::endl; \
			} \
			exit(0);\
		} else { \
			waitpid(pid, nullptr, 0); \
		} \
	}
#define TEST_BINARY_EQUALS(got, expected, bytes) { \
            uint8_t *_got = (uint8_t *)(got); \
            uint8_t *_expected = (uint8_t *)(expected); \
            if ( memcmp(_got, _expected, bytes) == 0 ) { \
                std::cout << VT220_GREEN << "PASSED." << VT220_RESET << "\n"; \
            } else { \
                std::cout << VT220_RED << "FAILED. Expected \""; \
                std::cout << _expected; \
                std::cout << "\" but got \""; \
                std::cout << _got; \
                std::cout << "\"" << VT220_RESET << std::endl; \
            } \
    }
#define TEST_TRUE(test)  { \
        pid_t pid; \
        if ( (pid = fork()) == 0 ) { \
            auto _test = test; \
            std::cout << "\t" << __FILE__ << "[" << __LINE__ << "]" << "..."; \
            std::cout << (_test? VT220_GREEN "PASSED": VT220_RED "FAILED") << "." << VT220_RESET << std::endl; \
            exit(0); \
        } else { \
            waitpid(pid, nullptr, 0); \
        } \
	}
#define TEST_FALSE(test) { \
        pid_t pid; \
        if ( (pid = fork()) == 0 ) { \
            auto _test = test; \
            std::cout << "\t" << __FILE__ << "[" << __LINE__ << "]" << "..."; \
            std::cout << (!_test? VT220_GREEN "PASSED": VT220_RED "FAILED") << "." << VT220_RESET << std::endl; \
            exit(0); \
        } else { \
            waitpid(pid, nullptr, 0); \
        } \
	}

#endif
