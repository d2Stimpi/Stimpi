using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;

namespace StimpiTest
{
    public class AssertException : Exception
    {
        public AssertException(string message) : base(message) { }
    }

    /// <summary>
    /// A failed check stops the test. The compiler fills in file and line, don't pass them.
    /// </summary>
    public static class Assert
    {
        public static void Fail(string message, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
        {
            throw new AssertException($"{file}({line}): {message}");
        }

        public static void IsTrue(bool condition, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
        {
            if (!condition)
                Fail("expected true, got false", file, line);
        }

        public static void IsFalse(bool condition, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
        {
            if (condition)
                Fail("expected false, got true", file, line);
        }

        public static void IsNull(object value, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
        {
            if (value != null)
                Fail($"expected null, got {value}", file, line);
        }

        public static void IsNotNull(object value, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
        {
            if (value == null)
                Fail("expected a value, got null", file, line);
        }

        public static void AreEqual<T>(T expected, T actual, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
        {
            if (!EqualityComparer<T>.Default.Equals(expected, actual))
                Fail($"expected {Print(expected)}, got {Print(actual)}", file, line);
        }

        public static void AreEqual(float expected, float actual, float tolerance, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0)
        {
            // Written so that NaN fails
            if (!(Math.Abs(expected - actual) <= tolerance))
                Fail($"expected {expected} +/- {tolerance}, got {actual}", file, line);
        }

        public static void Throws<TException>(Action action, [CallerFilePath] string file = "", [CallerLineNumber] int line = 0) where TException : Exception
        {
            try
            {
                action();
            }
            catch (TException)
            {
                return;
            }

            Fail($"expected {typeof(TException).Name}, nothing was thrown", file, line);
        }

        private static string Print(object value)
        {
            return value == null ? "null" : $"\"{value}\"";
        }
    }
}
