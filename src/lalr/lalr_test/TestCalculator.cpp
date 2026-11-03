//
// TestCalculator.cpp
// Copyright (c) Charles Baker. All rights reserved.
//

// #include <lalr/ParserStateMachine.hpp>
#include <lalr/GrammarCompiler.hpp>
#include <lalr/ErrorPolicy.hpp>
#include <lalr/ErrorCode.hpp>
#include <lalr/Parser.ipp>
#include <UnitTest++/UnitTest++.h>
#include <vector>
#include <initializer_list>

using namespace lalr;

SUITE( Calculator )
{
    struct EventSink : public ErrorPolicy
    {
        std::vector<int> expected_errors_;
        int errors_;

        EventSink()
        : expected_errors_()
        , errors_( 0 )
        {
        }

        EventSink( int expected_error )
        : expected_errors_()
        , errors_( 0 )
        {
            expected_errors_.push_back( expected_error );
        }

        EventSink( std::initializer_list<int> expected_errors )
        : expected_errors_()
        , errors_( 0 )
        {
            expected_errors_.insert( expected_errors_.end(), expected_errors.begin(), expected_errors.end() );
        }

        void lalr_error( int /*line*/, int /*column*/, int error, const char* /*format*/, va_list /*args*/ )
        {
            CHECK( errors_ < int(expected_errors_.size()) );
            if ( errors_ < int(expected_errors_.size()) )
            {
                CHECK_EQUAL( expected_errors_[errors_], error );
            }
            ++errors_;
        }
    };

    const char* calculator_grammar =
        "calculator { \n"
        "   %left '+' '-'; \n"
        "   %left '*' '/'; \n"
        "   %none integer; \n"
        "   %whitespace \"[ \\t\\r\\n]*\"; \n"
        "   expr: \n"
        "      expr '+' expr [add] | \n"
        "      expr '-' expr [subtract] | \n"
        "      expr '*' expr [multiply] | \n"
        "      expr '/' expr [divide] | \n"
        "      '(' expr ')' [compound] | \n"
        "      integer [integer] \n"
        "   ; \n"
        "   integer: \"[0-9]+\"; \n"
        "} \n"
    ;

    struct Calculator
    {
        GrammarCompiler compiler;
        int compile_errors;

        Calculator()
        : compiler()
        , compile_errors( 0 )
        {
            EventSink event_sink;
            compile_errors = compiler.compile( calculator_grammar, calculator_grammar + strlen(calculator_grammar), &event_sink );
        }

        bool calculate( const char* input, int* result, ErrorPolicy* event_sink )
        {
            Parser<const char*, int> parser( compiler.parser_state_machine(), event_sink );
            parser.parser_action_handlers()
                ( "add", [] ( const int* data, const ParserNode<>* /*nodes*/, size_t /*length*/ )
                    {
                        return data[0] + data[2];
                    }
                )
                ( "subtract", [] ( const int* data, const ParserNode<>* /*nodes*/, size_t /*length*/ )
                    {
                        return data[0] - data[2];
                    }
                )
                ( "multiply", [] ( const int* data, const ParserNode<>* /*nodes*/, size_t /*length*/ )
                    {
                        return data[0] * data[2];
                    }
                )
                ( "divide", [] ( const int* data, const ParserNode<>* /*nodes*/, size_t /*length*/ )
                    {
                        return data[0] / data[2];
                    }
                )
                ( "compound", [] ( const int* data, const ParserNode<>* /*nodes*/, size_t /*length*/ )
                    {
                        return data[1];
                    }
                )
                ( "integer", [] ( const int* /*data*/, const ParserNode<>* nodes, size_t /*length*/ )
                    {
                        return ::atoi( nodes[0].lexeme().c_str() );
                    }
                )
            ;
            parser.parse( input, input + strlen(input) );
            bool accepted = parser.accepted() && parser.full();
            if ( accepted && result )
            {
                *result = parser.user_data();
            }
            return accepted;
        }

        int calculate( const char* input )
        {
            EventSink event_sink;
            int result = 0;
            CHECK( calculate(input, &result, &event_sink) );
            CHECK_EQUAL( 0, event_sink.errors_ );
            return result;
        }
    };

    TEST_FIXTURE( Calculator, GrammarCompilesWithoutConflicts )
    {
        CHECK_EQUAL( 0, compile_errors );
        CHECK( compiler.parser_state_machine() );
    }

    TEST_FIXTURE( Calculator, Integers )
    {
        CHECK_EQUAL( 0, calculate("0") );
        CHECK_EQUAL( 7, calculate("7") );
        CHECK_EQUAL( 42, calculate("42") );
        CHECK_EQUAL( 1234567, calculate("1234567") );
    }

    TEST_FIXTURE( Calculator, BinaryOperators )
    {
        CHECK_EQUAL( 5, calculate("2 + 3") );
        CHECK_EQUAL( -1, calculate("2 - 3") );
        CHECK_EQUAL( 6, calculate("2 * 3") );
        CHECK_EQUAL( 3, calculate("7 / 2") );
    }

    TEST_FIXTURE( Calculator, MultiplicationAndDivisionTakePrecedenceOverAdditionAndSubtraction )
    {
        CHECK_EQUAL( 7, calculate("1 + 2 * 3") );
        CHECK_EQUAL( 7, calculate("2 * 3 + 1") );
        CHECK_EQUAL( -5, calculate("1 - 2 * 3") );
        CHECK_EQUAL( 5, calculate("2 * 3 - 1") );
        CHECK_EQUAL( 4, calculate("1 + 6 / 2") );
        CHECK_EQUAL( 4, calculate("6 / 2 + 1") );
        CHECK_EQUAL( -2, calculate("1 - 6 / 2") );
        CHECK_EQUAL( 2, calculate("6 / 2 - 1") );
    }

    TEST_FIXTURE( Calculator, OperatorsAssociateLeft )
    {
        CHECK_EQUAL( 0, calculate("5 - 3 - 2") );
        CHECK_EQUAL( 4, calculate("10 - 3 - 2 - 1") );
        CHECK_EQUAL( 2, calculate("16 / 4 / 2") );
        CHECK_EQUAL( 1, calculate("100 / 10 / 5 / 2") );
        CHECK_EQUAL( 4, calculate("5 - 3 + 2") );
        CHECK_EQUAL( 6, calculate("8 / 4 * 3") );
        CHECK_EQUAL( 6, calculate("1 + 2 + 3") );
        CHECK_EQUAL( 24, calculate("2 * 3 * 4") );
    }

    TEST_FIXTURE( Calculator, ParenthesesOverridePrecedenceAndAssociativity )
    {
        CHECK_EQUAL( 9, calculate("(1 + 2) * 3") );
        CHECK_EQUAL( 4, calculate("5 - (3 - 2)") );
        CHECK_EQUAL( 8, calculate("16 / (4 / 2)") );
        CHECK_EQUAL( 3, calculate("(3)") );
        CHECK_EQUAL( 3, calculate("((((3))))") );
        CHECK_EQUAL( 20, calculate("1 + 2 * (3 + 4) + 5") );
        CHECK_EQUAL( 21, calculate("((1 + 2) * (3 + 4))") );
    }

    TEST_FIXTURE( Calculator, WhitespaceIsIgnored )
    {
        CHECK_EQUAL( 7, calculate("1+2*3") );
        CHECK_EQUAL( 7, calculate("  1 +\t2\r\n*  3  ") );
        CHECK_EQUAL( 9, calculate("(\n1\n+\n2\n)\n*\n3\n") );
    }

    TEST_FIXTURE( Calculator, SyntaxErrorsAreRejected )
    {
        const char* inputs[] =
        {
            "",
            "1 +",
            "+ 1",
            "1 2",
            "1 + * 2",
            "(1 + 2",
            "1 + 2)",
            "()"
        };
        for ( const char* input : inputs )
        {
            EventSink event_sink( PARSER_ERROR_SYNTAX );
            int result = 0;
            CHECK( !calculate(input, &result, &event_sink) );
            CHECK_EQUAL( 1, event_sink.errors_ );
        }
    }

    TEST_FIXTURE( Calculator, LexicalErrorsAreRejected )
    {
        EventSink event_sink{ LEXER_ERROR_LEXICAL_ERROR, PARSER_ERROR_SYNTAX };
        int result = 0;
        CHECK( !calculate("1 + x", &result, &event_sink) );
        CHECK_EQUAL( 2, event_sink.errors_ );
    }
}
