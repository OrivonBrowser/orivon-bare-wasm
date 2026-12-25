// The iterators of std::array and std::string_view are pointers, as with libstdc++, which programs rely on.
#include <array>
#include <cstdio>
#include <string_view>
int main()
{
	std::array<unsigned char, 8> buffer{};
	unsigned char *last = buffer.data() + 3;
	std::string_view text = "hello";
	const char *first = text.begin();
	std::printf("%zu %c\n", static_cast<std::size_t>(std::end(buffer) - last), *first);
}
