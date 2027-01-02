MODULES := \
		src/Tuples.aui,src/Tuples.aum \
		src/Bounded.aui,src/Bounded.aum \
		src/Equality.aui,src/Equality.aum \
		src/Order.aui,src/Order.aum \
		src/Box.aui,src/Box.aum \
		src/Buffer.aui,src/Buffer.aum \
		src/ByteString.aui,src/ByteString.aum \
		src/StringBuilder.aui,src/StringBuilder.aum \
		src/Text.aui,src/Text.aum \
		src/Table.aui,src/Table.aum \
		src/Regex.aui,src/Regex.aum \
		src/Utf8.aui,src/Utf8.aum \
		src/Process.aui,src/Process.aum \
		src/IO/IO.aui,src/IO/IO.aum \
		src/IO/Terminal.aui,src/IO/Terminal.aum \
		src/IO/File.aui,src/IO/File.aum \
		src/IO/Filesystem.aui,src/IO/Filesystem.aum \
		src/IO/Serial.aui,src/IO/Serial.aum \
		src/GUI/Gtkdialog.aui,src/GUI/Gtkdialog.aum \
		test/Unit.aui,test/Unit.aum \
		test/Tuples.aui,test/Tuples.aum \
		test/Bounded.aui,test/Bounded.aum \
		test/Equality.aui,test/Equality.aum \
		test/Order.aui,test/Order.aum \
		test/Box.aui,test/Box.aum \
		test/Buffer.aui,test/Buffer.aum \
		test/ByteString.aui,test/ByteString.aum \
		test/StringBuilder.aui,test/StringBuilder.aum \
		test/Text.aui,test/Text.aum \
		test/Table.aui,test/Table.aum \
		test/Regex.aui,test/Regex.aum \
		test/Utf8.aui,test/Utf8.aum \
		test/Process.aui,test/Process.aum \
		test/IO/Terminal.aui,test/IO/Terminal.aum \
		test/IO/File.aui,test/IO/File.aum \
		test/IO/Filesystem.aui,test/IO/Filesystem.aum \
		test/IO/Serial.aui,test/IO/Serial.aum \
		test/GUI/Gtkdialog.aui,test/GUI/Gtkdialog.aum \
		test/Main.aui,test/Main.aum
TEST_BIN := test_bin

.DEFAULT: all
all: $(TEST_BIN)

$(TEST_BIN): src/*.aui src/*.aum src/*/*.aui src/*/*.aum test/*.aui test/*.aum test/*/*.aui test/*/*.aum
	../austral-c compile $(MODULES) --entrypoint=Standard.Test:Main --output=$(TEST_BIN)

.PHONY: clean
clean:
	rm -f $(TEST_BIN) $(TEST_BIN).c
